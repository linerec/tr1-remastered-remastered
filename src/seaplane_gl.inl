#include "machine_kit.h"
#include "seaplane_mesh.inl"

namespace trmod::seaplane {
namespace {
using city::gl;
const char* vert=R"GLSL(#version 450 core
layout(location=0) in uvec4 pos;
layout(location=1) in uvec4 info;
layout(location=0) uniform vec4 f[16];
layout(location=16) uniform int layer;
layout(binding=42) uniform sampler2DArray waves;
layout(binding=43) uniform sampler2D basin;
out vec3 n,world,p;
out vec4 base,surface;
out vec2 uv;
const vec2 tri[6]=vec2[6](vec2(0),vec2(1,0),vec2(1),vec2(0),vec2(1),vec2(0,1));
vec3 sea(vec2 xz){
    float h=f[15].w*(1.-smoothstep(112.,158.,xz.y*434./1024.));
    if(f[15].x<.5) return vec3(xz.x,h,xz.y);
    vec2 q=xz-vec2(184320.,-499712.)/434.;
    vec2 mk=textureLod(basin,q*f[14].xy+f[14].zw,0.).gb;
    float low=.82*(1.-smoothstep(.4,7.,32.*mk.x));
    vec3 d=textureLod(waves,vec3(q/420.,0.),0.).xyz*(1.-low)
          +textureLod(waves,vec3(q/67.,1.),0.).xyz*(1.-.8*low)
          +textureLod(waves,vec3(q/11.,2.),1.).xyz*(1.-.55*low);
    return vec3(xz.x,h,xz.y)+d*(1.-.86*mk.y);
}
void main(){
    vec3 eye=vec3(f[0].w,f[1].w,f[2].w);
    mat3 axes=mat3(f[8].xyz,f[9].xyz,f[10].xyz);
    if(layer==0) {
        p=uintBitsToFloat(pos.xyz);
        n=axes*unpackSnorm4x8(pos.w).xyz;
        base=unpackUnorm4x8(info.z);
        surface=unpackUnorm4x8(info.w);
        uv=uintBitsToFloat(info.xy);
        world=f[7].xyz+axes*p;
    } else {
        float signx=(gl_InstanceID&1)==0?-1.:1.,t=f[8].w;
        float spray=f[12].z,track=f[12].w;
        vec2 forward=f[12].xy,right=vec2(forward.y,-forward.x);
        vec2 c=tri[gl_VertexID%6];
        if(layer==1) {
            int cell=gl_VertexID/6;
            vec2 a=(vec2(cell%16,cell/16)+c)/vec2(16,104);
            float aft=a.y*66.-2.;
            float side=(a.x-.5)*5.;
            float x=track+.24*aft+side;
            vec2 at=f[7].xz+right*signx*x-aft*forward;
            world=sea(at);
            float edge=smoothstep(-2.,4.,aft)*(1.-smoothstep(19.,65.,aft));
            world.y+=.042+.84*spray*edge*(1.-smoothstep(0.,1.95,abs(side)));
            uv=vec2(side,aft);
            base=vec4(.68,.82,.96,spray*edge);
        } else if(layer==4) {
            // The bow sheet curls away from the step. It thins out at its torn edge.
            int cell=gl_VertexID/6;
            vec2 a=(vec2(cell%56,cell/56)+c)/vec2(56,12);
            float arch=6.75*a.x*(1.-a.x)*(1.-a.x);
            float x=track+.38+a.x*a.x*1.86+a.y*(.3+1.87*spray)*(.39+.61*arch);
            vec2 at=f[7].xz+right*signx*x+forward*(2.93-10.75*a.x);
            world=sea(at);
            world.y+=.04+arch*(.11+spray*2.12)*(1.-(1.-a.y)*(1.-a.y));
            uv=a;
            base=vec4(.76,.86,.96,arch*spray);
        } else {
            uvec4 bits=uint(gl_InstanceID)*uvec4(8323,137,993,401)+uvec4(7,3,21,13);
            bits=(bits^(bits>>16u))*0x7feb352du;
            bits=(bits^(bits>>15u))*0x846ca68bu;
            vec4 r=vec4(bits^(bits>>16u))*(1./4294967296.);
            float age=fract(r.x+t*(1.13+.82*r.z));
            float size;
            if(layer==2) {
                float z=3.3-r.w*3.6-age*(7.+9.*r.z);
                float h=age*(1.-age)*(1.4+spray*8.)*(.39+1.05*r.y);
                float x=track+.42+age*(1.+5.*r.w);
                vec2 at=f[7].xz+right*signx*x+z*forward;
                world=vec3(at.x,.14+h,at.y);
                bool mist=r.z>.86;
                size=mist?.09+.21*r.w:.006+.016*r.y;
                base=vec4(.76,.87,1.,spray*(mist?.24:1.)*(1.-age*age));
            } else {
                float x=signx*(track+.97*(r.z-.5));
                world=f[7].xyz+axes*vec3(x,-.15,8.*r.y-4.);
                world.y-=age*(.75+age*4.);
                world.xz-=forward*(age*(1.+age*7.));
                base=vec4(.81,.88,.98,(1.-age)*f[15].z);
                size=.007+.024*r.w;
            }
            uv=c*2.-1.;
            world+=size*(uv.x*f[0].xyz+uv.y*f[1].xyz)*vec3(1.,-1.,1.);
        }
    }
    vec3 d=(world-eye)*vec3(434.,-434.,434.);
    gl_Position=mat4(f[3],f[4],f[5],f[6])*vec4(dot(f[0].xyz,d),dot(f[1].xyz,d),dot(f[2].xyz,d),1.);
}
)GLSL";
const char* frag=R"GLSL(#version 450 core
layout(binding=41) uniform sampler2D grain;
layout(location=0) uniform vec4 f[16];
layout(location=16) uniform int layer;
in vec3 n,world,p;
in vec4 base,surface;
in vec2 uv;
out vec4 colour;
void main(){
    vec3 eye=vec3(f[0].w,f[1].w,f[2].w);
    vec3 v=normalize(eye-world);
    float night=f[7].w,t=f[8].w;
    float light=mix(1.,.126,night);
    float fog=1.-exp(-length(eye-world)*434./max(f[9].w,1.));
    float alpha=1.;
    vec3 lit;
    if(layer>0) {
        if(layer==1) {
            vec2 q=vec2(uv.x,.43*uv.y-t*3.7);
            vec2 a=texture(grain,.22*q).rg;
            float crest=1.-smoothstep(.25,2.33,abs(uv.x+a.y-.5));
            alpha=base.a*crest*smoothstep(.22,.64,a.x*.58+a.y*.42)*1.5;
        } else if(layer==4) {
            vec2 q=vec2(uv.x*2.-t*2.7,uv.y*.51-t*.88);
            vec3 curl=texture(grain,q).rgb;
            float edge=1.-smoothstep(.25,.98,uv.y+.45*(curl.g-.5));
            alpha=base.a*edge*(.42+curl.b)*smoothstep(.14,.57,curl.r);
        } else alpha=base.a*(1.-smoothstep(.09,1.,dot(uv,uv)));
        lit=base.rgb*(light*1.8+.11);
    } else {
        vec3 normal=normalize(n);
        if(dot(normal,v)<0.) normal=-normal;
        float metal=surface.y,rough=surface.x;
        int kind=int(surface.z*255.+.5);
        vec3 sun=normalize(mix(f[13].xyz,vec3(-.45,.71,-.53),night));
        vec3 reflected=reflect(-v,normal);
        float rim=pow(max(0.,1.-abs(dot(normal,v))),4.);
        vec2 q=vec2(p.z+p.x*.73,p.y-.48*p.x);
        vec3 mottled=texture(grain,q*.15).rgb;
        float brush=texture(grain,q*vec2(.16,2.1)).b;
        vec3 coat=base.rgb*base.rgb*(.71+.28*mottled.r+.17*brush);
        float sky=smoothstep(-.13,.6,reflected.y);
        vec3 env=mix(vec3(.023,.052,.087),vec3(.65,.79,.98),sky);
        float horizon=exp(-abs(reflected.y-.045)*25.);
        env+=horizon*vec3(.92,.68,.47)*texture(grain,reflected.xz*.96).g;
        float beam=max(0.,dot(sun,reflected));
        float shine=pow(beam,145.-100.*rough)*5.+.28*pow(beam,9.);
        float ao=mix(.64,1.,smoothstep(-.3,1.4,p.y));
        lit=coat*(.38+.76*max(dot(normal,sun),0.)+.14*normal.y)*ao;
        lit+=(.06+rim*.85+metal*.41)*(env*(.67+.28*mottled.g)+shine);
        lit*=light;
        lit+=night*rim*vec3(.078,.11,.17);
        if(kind==5) lit=base.rgb*base.rgb*(.58+1.46*exp(-abs(p.y-3.22)*2.6));
        if(kind==2) {
            lit+=vec3(.32,.093,.018)*exp(-abs(p.y-3.31)*2.5);
            alpha=.18+.62*rim;
        }
        if(kind==4) {
            float d=length(uv*2.-1.);
            if(d>1.) discard;
            float angle=atan(uv.x-.5,uv.y-.5);
            alpha=.16+.28*smoothstep(.91,1.,d)+.08*sin(angle*2.)+.045*cos(d*133.);
            lit=vec3(.55,.67,.89)*light;
        }
    }
    colour=vec4(mix(lit,f[11].xyz,fog),clamp(alpha,0.,1.));
}
)GLSL";
unsigned program=0,vao=0,vbo=0,waterVao=0;
int first[model::Count+1]={};
bool open() {
    if(program) return true;
    if(!boat::linkBoat(program,vert,frag)) return false;
    gl.CreateVertexArrays(1,&vao);
    gl.CreateVertexArrays(1,&waterVao);
    gl.CreateBuffers(1,&vbo);
    gl.VertexArrayVertexBuffer(vao,0,vbo,0,sizeof(kit::Vertex));
    for(unsigned a=0;a<2;++a) {
        gl.EnableVertexArrayAttrib(vao,a);
        gl.VertexArrayAttribIFormat(vao,a,4,city::U32,16*a);
        gl.VertexArrayAttribBinding(vao,a,0);
    }
    kit::Mesh q;
    std::vector<kit::Vertex> vertices;
    for(int i=0;i<model::Count;++i) {
        q.v.clear(); q.i.clear();
        model::make(q,model::Part(i));
        for(auto n:q.i) vertices.push_back(q.v[n]);
        first[i+1]=int(vertices.size());
    }
    gl.NamedBufferData(vbo,ptrdiff_t(vertices.size()*sizeof(kit::Vertex)),vertices.data(),city::STATIC);
    log("seaplane: %d triangles",first[model::Count]/3);
    return true;
}
}
void close_gl() {
    if(!program) return;
    gl.DeleteProgram(program); gl.DeleteBuffers(1,&vbo);
    gl.DeleteVertexArrays(1,&vao); gl.DeleteVertexArrays(1,&waterVao);
    program=0;
}
void draw(float f[][4]) {
    Run r;
    if(!snapshot(r)) return;
    using namespace model;
    const auto& a=r.plane;
    float x=f[0][3],z=f[2][3],d=hypotf(x-a.x,z-a.z),shore=hypotf(x-pier,z-gap);
    if((d>550 && shore>230) || !open()) return;
    gl.UseProgram(program); gl.BindVertexArray(vao);
    gl.BindTextureUnit(41,boat::noiseTile); gl.BindSampler(41,0);
    gl.ProgramUniform1i(program,16,0);
    gl.DepthMask(1);
    f[8][3]=r.ticks*boat::dt;
    auto axes=[&](const Mat& m) {
        f[7][0]=m.t.x; f[7][1]=m.t.y; f[7][2]=m.t.z;
        for(int i=0;i<3;++i) for(int j=0;j<3;++j) f[8+i][j]=m.m[j][i];
        gl.ProgramUniform4fv(program,0,16,f[0]);
    };
    auto part=[&](Part which,Mat m) {
        axes(m);
        gl.DrawArraysInstanced(city::TRIS,first[which],first[which+1]-first[which],1);
    };
    Mat body=move({a.x,a.y,a.z})*ry(a.yaw)*rx(-a.pitch)*rz(-a.roll);
    if(shore<230) {
        part(Lorry,move({346*block,2560.f/434,139*block})*ry(-pi*.5f));
        Mat boatAt=move({pier+launchZ,bob(r),gap-launchSide})*ry(pi*.5f);
        part(Launch,boatAt);
        if(r.phase==Load) {
            float u=loading(r);
            float lift=boat::clamp(u*2);
            part(Crate,boatAt*move({4.28f*u,1.53f+.83f*lift+.2f*sinf(lift*pi),0})*rz(.29f*sinf(pi*lift)));
            for(int i=r.boxes+1;i<4;++i)
                part(Crate,boatAt*move({0,.72f+(i-r.boxes-1)*.47f,-1.51f}));
        }
    }
    if(d>550) return;
    if(r.horn>0) part(Smack,move({r.smack.x,0,r.smack.z})*ry(-pi*.25f));
    part(HullSkin,body);
    float slide=r.phase==Load?1.f:r.phase==Engines?boat::clamp(1-r.age/32.f):0;
    part(Door,body*move({0,0,-1.65f*slide}));
    for(int i=0;i<2;++i) {
        Mat m=body*move({i?engine:-engine,shaft,nose})*rz(r.spin[i]);
        if(r.power[i]<.37f) part(Blade,m);
    }
    gl.DepthMask(0);
    part(Glass,body);
    for(int i=0;i<2;++i) if(r.power[i]>=.37f)
        part(Disc,body*move({i?engine:-engine,shaft,nose})*rz(r.spin[i]));
    if(d>275) return;
    gl.BindVertexArray(waterVao);
    int waves=0,mask=0;
    if(boat::binding && boat::oceanBounds(f[14])) {
        boat::binding(0x8C1D,27,&waves);
        boat::binding(0x8069,29,&mask);
    }
    gl.BindTextureUnit(42,waves); gl.BindTextureUnit(43,mask);
    gl.BindSampler(42,0); gl.BindSampler(43,0);
    f[15][3]=tide::now();
    f[15][0]=waves && mask?1.f:0.f;
    f[15][2]=boat::clamp(1-r.age/130.f);
    f[12][0]=sinf(a.yaw); f[12][1]=cosf(a.yaw);
    f[12][2]=r.spray; f[12][3]=track;
    axes(body);
    auto batch=[](int layer,int n,int count) {
        gl.ProgramUniform1i(program,16,layer);
        gl.DrawArraysInstanced(city::TRIS,0,n,count);
    };
    if(r.spray>0) {
        batch(1,16*104*6,2);
        batch(4,56*12*6,2);
        batch(2,6,1800+int(6900*r.spray));
    }
    if(r.phase==Climb && r.age<130) batch(3,6,2200);
}
}
