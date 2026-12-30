// One stream and two draws. The three lays of the line are shaded in
// cylindrical coordinates so the twist can fade away before it aliases.
#include "hook_draw.h"
#include "rescue.h" // JOY rescue
#include "torch.h" // JOY torch
#include <mutex>
#include <atomic>
#include <cstddef>

namespace trmod { namespace hook {
namespace {
Picture frame;
std::mutex gate;
std::atomic<bool> visible{false};
struct Vertex { float x,y,z,w; V colour; float twist; };
constexpr int capacity=32768;
Vertex stream[capacity];
int used;
using U=unsigned;
using B=unsigned char;
#define API(X) \
    X(void,CreateBuffers,(int,U*)) X(void,CreateVertexArrays,(int,U*)) \
    X(void,NamedBufferData,(U,ptrdiff_t,const void*,U)) X(void,NamedBufferSubData,(U,ptrdiff_t,ptrdiff_t,const void*)) \
    X(void,VertexArrayVertexBuffer,(U,U,U,ptrdiff_t,int)) X(void,EnableVertexArrayAttrib,(U,U)) \
    X(void,VertexArrayAttribFormat,(U,U,int,U,B,U)) X(void,VertexArrayAttribBinding,(U,U,U)) \
    X(U,CreateShader,(U)) X(void,ShaderSource,(U,int,const char* const*,const int*)) X(void,CompileShader,(U)) \
    X(U,CreateProgram,()) X(void,AttachShader,(U,U)) X(void,LinkProgram,(U)) X(void,GetProgramiv,(U,U,int*)) \
    X(void,DeleteShader,(U)) X(void,BindVertexArray,(U)) X(void,UseProgram,(U)) X(void,GetIntegerv,(U,int*)) \
    X(void,BlendFuncSeparate,(U,U,U,U)) /* JOY rescue */ \
    X(void,Enable,(U)) X(void,Disable,(U)) X(B,IsEnabled,(U)) X(void,DepthMask,(B)) X(void,DrawArrays,(U,int,int))
struct GL {
#define FN(ret,name,params) ret (__stdcall* name) params;
    API(FN)
#undef FN
    U buffer=0,array=0,program=0;
    int slot=0;
    bool setup(void* (*load)(const char*)) {
#define GET(ret,name,params) if (!(name=reinterpret_cast<decltype(name)>(load("gl" #name)))) return false;
        API(GET)
#undef GET
        constexpr const char* vs=R"(#version 400 core
layout(location=0) in vec4 p;
layout(location=1) in vec4 tex;
out vec4 c;
void main(){ gl_Position=p; c=tex; })";
        constexpr const char* fs=R"(#version 400 core
in vec4 c;
out vec4 colour;
void main(){
    float fade=1.-smoothstep(1.8,5.4,fwidth(c.a));
    float lay=.85+.15*cos(c.a);
    float hemp=lay*(.94+.06*sin(c.a*4.));
    vec3 albedo=c.rgb*mix(.86,hemp,fade);
    colour=vec4(albedo*albedo,1.);
})";
        program=CreateProgram();
        auto shader=[&](U type,const char* src) {
            U k=CreateShader(type); ShaderSource(k,1,&src,nullptr); CompileShader(k);
            AttachShader(program,k); DeleteShader(k);
        };
        shader(0x8B31,vs); shader(0x8B30,fs); LinkProgram(program);
        int ok=0; GetProgramiv(program,0x8B82,&ok);
        if (!ok) return false;
        CreateBuffers(1,&buffer); CreateVertexArrays(1,&array);
        NamedBufferData(buffer,8*sizeof stream,nullptr,0x88E0);
        VertexArrayVertexBuffer(array,0,buffer,0,sizeof(Vertex));
        for (U i=0;i<2;++i) {
            EnableVertexArrayAttrib(array,i); VertexArrayAttribFormat(array,i,4,0x1406,0,i*16);
            VertexArrayAttribBinding(array,i,0);
        }
        return true;
    }
    void show(int body,bool light=false) { // JOY rescue
        if (!used) return;
        int prog=0,vao=0,mask=0;
        GetIntegerv(0x8B8D,&prog); GetIntegerv(0x85B5,&vao); GetIntegerv(0x0B72,&mask);
        constexpr U states[]={0x0B71,0x0B44,0x0BE2,0x0C11,0x0B90};
        B was[5];
        for (int i=0;i<5;++i) { was[i]=IsEnabled(states[i]); (i?Disable:Enable)(states[i]); }
        slot=(slot+1)%8;
        ptrdiff_t offset=ptrdiff_t(slot)*sizeof stream;
        NamedBufferSubData(buffer,offset,ptrdiff_t(used)*sizeof(Vertex),stream);
        VertexArrayVertexBuffer(array,0,buffer,offset,sizeof(Vertex));
        UseProgram(program); BindVertexArray(array); DepthMask(1);
        if (light) { // JOY rescue
            int sr,dr,sa,da;
            GetIntegerv(0x80C9,&sr); GetIntegerv(0x80C8,&dr);
            GetIntegerv(0x80CB,&sa); GetIntegerv(0x80CA,&da);
            Enable(states[2]); DepthMask(0);
            BlendFuncSeparate(1,1,0,1);
            DrawArrays(4,0,body);
            BlendFuncSeparate(sr,dr,sa,da);
        } else if (body) DrawArrays(4,0,body);
        if (body<used) { Disable(states[0]); DepthMask(0); DrawArrays(4,body,used-body); }
        DepthMask(B(mask));
        for (int i=0;i<5;++i) (was[i]?Enable:Disable)(states[i]);
        UseProgram(U(prog)); BindVertexArray(U(vao));
    }
} gl;
#undef API
constexpr float tau=6.28318531f;
constexpr V brass{.93f,.65f,.29f}, iron{.34f,.32f,.28f}, wood{.47f,.20f,.08f}, hemp{.94f,.76f,.52f};
void tri(Vertex a,Vertex b,Vertex c) {
    if (used+3>capacity) return;
    stream[used++]=a; stream[used++]=b; stream[used++]=c;
}
void quad(Vertex a,Vertex b,Vertex c,Vertex d) { tri(a,b,c); tri(c,d,a); }
struct Painter {
    V eye,x,y,z,sun,ambient;
    float px,py,pz,pw,scale;
    Vertex project(V point,V c,float t=0) const {
        V p=point-eye;
        float d=dot(p,z);
        return {px*dot(p,x),py*dot(p,y),pz*d+pw,-d,c,t};
    }
    void tube(V a,V b,float r,float end,V tint,int sides=10,float offset=-1) const {
        V axis=unit(b-a);
        V u=unit(cross(axis,fabsf(axis.y)>.95f?V{1,0,0}:down)),v=cross(axis,u);
        bool line=offset>=0;
        float length=len(b-a);
        float r0=line ? hi(r,len(a-eye)*scale):r, r1=line ? hi(end,len(b-eye)*scale):end;
        Vertex prev{},last{};
        V half=unit(sun+unit(eye-a));
        for (int i=0;i<=sides;++i) {
            float angle=tau*float(i)/float(sides);
            V n=u*cosf(angle)+v*sinf(angle);
            float rim=fabsf(dot(unit(eye-a),n));
            float lit=(line?.57f:.36f)+.7f*hi(0,dot(n,sun));
            if (line) lit*=.32f+.82f*clamp(rim*1.8f,0,1);
            float shine=hi(0,dot(n,half)); shine*=shine; shine*=shine; shine*=shine;
            V c=tint*lit+V{1,.94f,.82f}*(shine*shine*(line?.21f:.72f));
            c={c.x*ambient.x,c.y*ambient.y,c.z*ambient.z};
            float t=angle*3+offset*.39f;
            Vertex p=project(a+n*r0,c,line?t:0),q=project(b+n*r1,c,line?t+length*.39f:0);
            if (i) {
                quad(prev,last,q,p);
                if (!line) { tri(project(a,tint*.42f),prev,p); tri(project(b,tint*.55f),q,last); }
            }
            prev=p; last=q;
        }
    }
    void cord(Strand l) const {
        V a=l.a;
        float offset=0;
        int count=l.sag>0?12:1;
        for (int i=1;i<=count;++i) {
            float t=float(i)/count;
            V b=mix(l.a,l.b,t)+down*(4*l.sag*t*(1-t));
            tube(a,b,2.8f,2.8f,hemp,8,offset);
            offset+=len(b-a); a=b;
        }
    }
    void ironwork(V a,V f,bool open) const {
        V r=unit(cross(down,f)),u=cross(f,r);
        tube(a-f*7,a+f*51,6,5,iron);
        tube(a+f*4,a+f*12,9,9,brass);
        tube(a+f*46,a+f*58,10,2,brass);
        for (int i=0;i<3;++i) {
            float t=i*tau/3;
            V side=r*cosf(t)+u*sinf(t);
            V q=a+f*45, p=q+side*(open?32.f:10.f)-f*13;
            tube(q,p,6,4,iron,7);
            tube(p,p-f*23-side*(open?6.f:1.f),5,1,brass,7);
        }
    }
    void thrower(V a,V f,float spin) const {
        V r=unit(cross(down,f)),u=cross(f,r),b=a+f*51-u*37;
        tube(a+u*50,a-u*28,14,18,wood);
        tube(b-f*108+u*7,b+f*95+u*7,21,16,wood);
        tube(b-f*113+u*7,b-f*107+u*7,22,22,iron);
        tube(b-f*84+u*7,b-f*80+u*7,22,22,brass);
        tube(a+u*42,a+u*50,16,16,brass);
        for (int k=0;k<7;++k) tube(a+u*(k*4.f),a+u*(k*4.f+2),18,18,iron);
        tube(b-f*79,b+f*124,17,13,brass,16);
        for (float k : {-76.f,-40.f,42.f,108.f,118.f}) tube(b+f*k,b+f*(k+5),19,19,iron,14);
        V c=b-u*39;
        tube(c-r*24,c+r*24,29,29,wood,16);
        for (int i=0;i<11;++i) tube(c+r*(i*4.f-22),c+r*(i*4.f-19),31,31,hemp*.72f,16);
        for (float k : {-27.f,24.f}) tube(c+r*k,c+r*(k+4),36,36,brass,18);
        for (int j : {-1,1}) {
            V side=r*float(j);
            tube(c+side*28,c+side*30,28,28,iron,18);
            for (int i=0;i<6;++i) {
                V lug=c+side*30+(u*cosf(tau*i/6)+f*sinf(tau*i/6))*19;
                tube(lug,lug+side*3,3,3,brass,6);
            }
        }
        V key=c+r*34;
        tube(c+r*28,key,9,9,iron);
        V arm=key+(f*cosf(spin)+u*sinf(spin))*26;
        tube(key,arm,5,4,brass); tube(arm,arm+r*13,6,5,wood);
    }
    void sight(const Picture& p) const {
        Vertex center=project(p.mark,{});
        float cx=0,cy=0;
        if (p.locked && center.w>1) { cx=center.x/center.w; cy=center.y/center.w; }
        for (int pass=0;pass<2;++pass) {
            V c=pass ? (p.locked?V{1,.88f,.63f}:V{.91f,.91f,.87f}) : V{.12f,.09f,.06f};
            float r=p.locked?8.f:12.f,w=pass?(p.locked?1.f:.62f):1.9f;
            auto at=[&](float t,float d)->Vertex {
                return {cx+d*cosf(t)*scale*px,cy+d*sinf(t)*scale*fabsf(py),0,1,c,0};
            };
            for (int i=0;i<48;++i) {
                if (!p.locked && (i+3)%12<6) continue;
                float t=tau*i/48,b=tau*(i+1)/48;
                quad(at(t,r-w),at(t,r+w),at(b,r+w),at(b,r-w));
            }
        }
    }
};
#include "rescue_draw.inl" // JOY rescue
#include "torch_model.inl" // JOY torch
}
void picture(const Picture& p) {
    std::lock_guard<std::mutex> lock(gate);
    frame=p;
    visible=p.count || p.weapon || p.hook || p.aiming;
}
int pictureRoom() {
    if (torch::carried>=0) return torch::carried; // JOY torch
    if (!visible.load()) return rescue::active?253:-1; // JOY rescue
    std::lock_guard<std::mutex> lock(gate);
    return frame.room;
}
void draw(void* (*load)(const char*),const float* rows,const float* proj,float night,const float* light) {
    const bool electric=torch::carried>=0; // JOY torch
    if (!visible.load() && !electric && !rescue::active) return; // JOY rescue
    Picture p;
    { std::lock_guard<std::mutex> lock(gate); p=frame; }
    static const bool ready=gl.setup(load);
    if (!ready) return;
    used=0;
    V ambient=mix({1,1,1},{.54f,.60f,.76f},night)*p.light;
    if (light) ambient={clamp(light[0],.38f,1.3f),clamp(light[1],.4f,1.3f),clamp(light[2],.46f,1.3f)};
    Painter brush{{rows[3],rows[7],rows[11]},{rows[0],rows[1],rows[2]},{rows[4],rows[5],rows[6]},
        {rows[8],rows[9],rows[10]},p.sun,ambient,proj[0],proj[5],proj[10],proj[14],.00245f/fabsf(proj[5])};
    for (int i=0;i<p.count;++i) brush.cord(p.lines[i]);
    if (p.weapon) brush.thrower(p.palm,p.aim,p.spin);
    if (p.hook) brush.ironwork(p.head,p.way,p.open);
    if(electric && used+4000<=capacity){ // JOY torch
        const auto g=torch::handle();
        V f{g.dir[0],g.dir[1],g.dir[2]};
        hand_torch(brush,{g.at[0],g.at[1],g.at[2]},f,unit(reject(down*(-1),f)),true);
    }
    int body=used;
    if (p.aiming) brush.sight(p);
    gl.show(body);
    if (rescue::active) rescueDraw(brush,rescue::read()); // JOY rescue
}
} }
