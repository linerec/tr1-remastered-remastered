// Separate small program. The same corners and program run in the offline viewer.
namespace play_gl {
const char* const vertex=R"GLSL(#version 450 core
layout(std430,binding=7) readonly buffer Mesh { vec4 q[]; };
layout(location=0) uniform vec4 clip[4];
layout(location=4) uniform vec4 light;
out vec2 uv;
out vec3 pos;
flat out vec3 info;
void main() {
    vec4 a=q[gl_VertexID*2], b=q[gl_VertexID*2+1];
    uv=vec2(a.w,b.x);
    pos=a.xyz;
    info=b.yzw;
    if(info.x==-2.) {
        float wave=sin(uv.x*3.1416)*sin(uv.y*3.1416);
        pos.z+=wave*.011*sin(3.*light.x+uv.x*9.);
    }
    vec4 p=vec4(pos,1.);
    gl_Position=vec4(dot(clip[0],p),dot(clip[1],p),dot(clip[2],p),dot(clip[3],p));
}
)GLSL";
const char* const pixel=R"GLSL(#version 450 core
layout(binding=86) uniform sampler2DArray hide;
layout(location=4) uniform vec4 light;
in vec2 uv;
in vec3 pos;
flat in vec3 info;
layout(location=0) out vec4 result;
float grain(vec2 p) {
    vec3 f=fract(p.xyx*vec3(.1031,.1030,.0973));
    f+=dot(f,f.yzx+33.33);
    return fract((f.x+f.y)*f.z)-.5;
}
void main() {
    float t=light.x, wick=light.y;
    vec3 c;
    float alpha=1.;
    if(info.x==-2.) {
        vec2 p=uv*vec2(3.,1.8)-vec2(1.5,.92);
        float threads=.027*sin(p.x*1297.)+.026*sin(p.y*1402.)+.024*grain(floor(p*360.));
        float streak=.06*grain(vec2(floor(p.x*100.),1.))+.04*grain(vec2(0.,floor(p.y*93.)));
        float breath=sin(p.x*7.+t*2.+p.y*p.y*2.);
        p.x-=.22;
        float f=1./(1.+.33*dot(p,p));
        float hem=smoothstep(0.,.13,min(1.5-abs(p.x),.9-abs(p.y+.02)));
        c=mix(vec3(.58,.11,.024),vec3(1.,.75,.3),f*f);
        float flicker=0.;
        for(int j=0;j<5;++j) {
            if((int(light.w)&(1<<j))==0) continue;
            vec2 d=p-vec2(-1.34+.56*float(j),-.66);
            flicker+=exp(-12.*dot(d,d))*(.85+.15*sin(17.*t+float(j)));
        }
        c=mix(c,vec3(1.,.24,.016),min(flicker,.84));
        c*=.6+.4*hem+threads+streak+.033*breath+.018*sin(15.*t);
        c=vec3(.022,.011,.009)+c*wick;
    } else if(info.x<0.) {
        uint rgb=uint(info.z);
        c=vec3(rgb>>16,(rgb>>8)&255u,rgb&255u)/255.;
        vec3 n=normalize(cross(dFdx(pos),dFdy(pos)));
        vec3 d=vec3(1.63,.88,1.94)-pos;
        float lamp=wick/(1.+.35*dot(d,d));
        c=c*c*(.18+.17*light.z+.55*lamp+abs(dot(n,normalize(d)))*(.12+.47*lamp));
        if(rgb==0xffed94u) c=vec3(1.,.7,.22)*step(.01,wick);
    } else {
        vec3 st=vec3(uv,info.x);
        vec4 sample1=texture(hide,st);
        if(info.y>0.) {
            float level=log2(max(1.,info.y*620.));
            sample1=textureLod(hide,st,level);
        }
        if(sample1.a<.008) discard;
        c=sample1.rgb/sample1.a;
        alpha=sample1.a;
        if(info.z==2.) {
            vec2 a=pos.z < -10. ? vec2(3.65-pos.x,pos.y+1.01) : pos.xy;
            if(pos.z>.30) a=vec2((2.55-pos.x)/.45,(pos.y-.55)/.45);
            if(abs(a.x)>1.5 || a.y<0. || a.y>1.8) discard;
            c=c*c*vec3(.45,.34,.27)+vec3(.022,.006,.002);
            alpha*=.93;
        } else {
            c=c*c*(.32+.68*wick);
            if(info.z==3.) alpha*=.88;
        }
    }
    result=vec4(c*alpha,alpha);
}
)GLSL";
struct Store { unsigned buffer=0,texture=0; };
template<class GL> void release(GL& api,Store& store) {
    if (store.buffer) api.DeleteBuffers(1,&store.buffer);
    if (store.texture) api.DeleteTextures(1,&store.texture);
    store={};
}
template<class GL> void draw(GL& api,Store& store,unsigned programId,unsigned vao,silk::Stage& art,const float* rows,float day) {
    if(!store.buffer) {
        api.CreateBuffers(1,&store.buffer);
        api.NamedBufferData(store.buffer,sizeof art.data,nullptr,0x88e8);
        api.CreateTextures(0x8c1a,1,&store.texture);
        api.TextureStorage3D(store.texture,9,0x8058,256,256,silk::Plates);
        static uint32_t pixels[65536];
        for(int i=0;i<silk::Plates;++i) {
            silk::Knife{pixels}.make(silk::Plate(i));
            api.TextureSubImage3D(store.texture,0,0,0,i,256,256,1,0x1908,0x1401,pixels);
        }
        api.GenerateTextureMipmap(store.texture);
        api.TextureParameteri(store.texture,0x2801,0x2703);
        api.TextureParameteri(store.texture,0x2802,0x812f);
        api.TextureParameteri(store.texture,0x2803,0x812f);
    }
    api.NamedBufferSubData(store.buffer,0,sizeof(silk::Corner)*art.n,art.data);
    api.BindBufferBase(0x90d2,7,store.buffer);
    api.BindTextureUnit(86,store.texture); api.BindSampler(86,0);
    api.BindVertexArray(vao);
    api.UseProgram(programId);
    api.ProgramUniform4fv(programId,0,4,rows);
    int fires=0;
    for(int i=0;i<art.q.fires();++i) fires|=1<<silk::order[i];
    const float lamp[]={art.t,art.power,day,float(fires)};
    api.ProgramUniform4fv(programId,4,1,lamp);
    api.Enable(0x0b71); api.DepthFunc(0x0203); api.Disable(0x0b44);
    api.DepthMask(1); api.Disable(0x0be2);
    api.DrawArraysInstanced(4,0,art.opaque,1);
    api.Enable(0x0be2); api.BlendFuncSeparate(1,0x0303,0,1);
    api.DrawArraysInstanced(4,art.opaque,art.n-art.opaque,1);
    api.Disable(0x0be2);
    api.BindBufferBase(0x90d2,7,0); api.BindTextureUnit(86,0);
}
#ifndef SILK_VIEW
Store fittings;
void paint(const View& v,const double* cam) {
    if(!st.p_silk || cam[0]<380*1024 || cam[2]>120*1024) return;
    size_t size=0;
    const auto* p=static_cast<const float*>(section("PIER",size));
    if(!p || size<20) return;
    const float c=p[3],s=p[4];
    const float dx=float(p[0]-cam[0])+434*silk::screen*c,dz=float(p[2]-cam[2])+434*silk::screen*s;
    if (dx*dx+dz*dz>434*434*52*52) return;
    static silk::Stage art;
    const float her[3]={p[0]+434*(c*28.67f+s*2.55f),p[1]+434*silk::deck,p[2]+434*(s*28.67f-c*2.55f)};
    if (!people_beat(ActFiddle,her,art.beat,art.tall)) art.beat=-1;
    art.draw(silk::house,silk::read(),float(v.seconds),dx*c+dz*s<0);
    const float local[3][4]={{-434*s,0,434*c,dx},{0,-434,0,float(cam[1]-p[1])-434*(silk::deck+silk::sill)},{434*c,0,434*s,dz}};
    float rows[4][4]={};
    for(int i=0;i<4;++i) {
        rows[i][3]=v.proj[12+i];
        for(int j=0;j<4;++j) for(int k=0;k<3;++k) for(int l=0;l<3;++l)
            rows[i][j]+=v.proj[k*4+i]*v.rows[k*4+l]*local[l][j];
    }
    draw(gl,fittings,st.p_silk,st.vao[2],art,rows[0],1.f-v.night);
}
#endif
}
