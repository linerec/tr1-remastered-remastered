namespace ice_gl {
using namespace trmod::parlour;
constexpr const char* vertex=R"GLSL(#version 450 core
layout(std430,binding=7) readonly buffer Mesh { vec4 q[]; };
layout(location=0) uniform vec4 clip[4];
out vec3 pos,normal;
flat out vec3 base;
flat out int mat;
void main(){
    vec4 a=q[gl_VertexID*2],b=q[gl_VertexID*2+1];
    pos=a.xyz; normal=b.xyz; mat=int(b.w);
    uint k=uint(a.w);
    base=pow(vec3(k>>16,(k>>8)&255u,k&255u)/255.,vec3(2.2));
    vec4 p=vec4(pos,1.);
    gl_Position=vec4(dot(clip[0],p),dot(clip[1],p),dot(clip[2],p),dot(clip[3],p));
}
)GLSL";
constexpr const char* pixel=R"GLSL(#version 450 core
layout(binding=86) uniform sampler2D grain;
layout(location=4) uniform vec4 eye;
layout(location=5) uniform vec4 lamp;
in vec3 pos,normal;
flat in vec3 base;
flat in int mat;
layout(location=0) out vec4 colour;
void main(){
    vec3 v=normalize(eye.xyz-pos);
    vec3 n=normalize(normal);
    if(dot(n,v)<0.) n=-n;
    vec3 a=base;
    float gloss=.11, power=36., alpha=1.;
    vec2 uv=abs(n.y)>.75 ? pos.xz : pos.xy+pos.z*vec2(.47,.08);
    if(abs(n.x)>.98) uv=pos.zy;
    float frost=texture(grain,uv*5.).r-.5;
    if(mat==1){ gloss=1.4; power=100.; }
    if(mat==2){
        vec2 f=vec2(uv.x+uv.y,uv.y-uv.x)*86.;
        vec2 g=abs(fract(f)-.5);
        float rim=smoothstep(.30,.45,max(g.x,g.y));
        a*=.69+.44*rim+frost*.27;
        n=normalize(n+vec3(.09*sin(6.283*f),0.));
    }
    if(mat==3){ n=normalize(n+vec3(frost*.12,frost*.08,0)); gloss=.63; power=79.; a*=1.+.23*frost; }
    if(mat==4)alpha=.033;
    if(mat==11) {
        gloss=.7; power=112.;
        float groove=length(pos.xz-vec2(-.026,0.));
        a+=vec3(.027,.023,.052)*(.75+.25*cos(groove*2400.))*pow(abs(dot(v,normalize(pos))),4.);
    }
    if(mat==9) a*=.97+.17*frost;
    if(mat==10) a*=vec3(.52,.65,.88)+vec3(3.,1.6,.35)*smoothstep(.0,.22,.33-pos.y);
    if(mat==5){ a*=.9+.35*frost; gloss=.03; }
    if(mat==6){
        float nut=texture(grain,uv*.85).r;
        a*=.97+frost*.24-.46*smoothstep(.74,.9,nut);
    }
    if(mat==7){
        vec2 w=pos.xz*100.;
        w+=vec2(1.7*cos(w.y*.64+lamp.z),sin(w.x*.29-lamp.z));
        float edge=length(max(abs(pos.xz)-vec2(.17,.10),vec2(0.)));
        a*=.36+.76*smoothstep(0.,.08,edge);
        n=normalize(n+vec3(.065*sin(w.y+lamp.z*3.),0.,.052*cos(w.x+w.y*.45-lamp.z*3.2)));
        a*=.84+.16*cos(w.x+w.y+lamp.z*2.);
        a*=.5+.5*smoothstep(.12,.2,length(pos.xz));
        gloss=1.1; power=154.;
    }
    if(mat==8){
        float vein=texture(grain,pos.xz*.055+frost*.0009).r;
        a*=.97+.08*frost-.28*exp(-abs(vein-.48)*53.);
        a*=.42+.58*smoothstep(.0,.15,length(max(abs(pos.xz-vec2(.019,0.))-vec2(.32,.2),vec2(0.))));
        gloss=.54; power=72.;
    }
    vec3 l=normalize(vec3(-1.24,1.29,.13)-pos);
    vec3 r=reflect(-v,n);
    vec3 warm=vec3(1.,.70,.43)*lamp.x;
    float day=lamp.y;
    vec3 light=vec3(.18,.17,.155)+day*vec3(.39,.46,.54)*max(0.,-n.x)+warm*(.34+.71*max(0.,dot(n,l)));
    vec3 c=a*light+gloss*warm*pow(max(0.,dot(n,normalize(l+v))),power);
    if(mat==1 || mat==3 || mat==7 || mat==8) {
        float window=smoothstep(.82,.89,-r.x)*smoothstep(.04,.1,abs(r.y+.24));
        c+=gloss*(.35*day*window+warm*.5*smoothstep(.93,.985,dot(r,l))+.047);
    }
    if(mat==1){
        float horizon=smoothstep(-.16,.04,r.y);
        c*=.38+.45*horizon+.17*cos(23.*r.y+6.*r.x);
        c+=warm*(.24*pow(1.-abs(dot(v,n)),3.)+.42*smoothstep(.86,.99,cos(30.*r.y+r.x*3.)));
    }
    if(mat==7){
        c+=day*vec3(.26,.38,.46)*smoothstep(.54,.97,cos(r.x*18.+r.y*8.))*pow(1.-abs(dot(n,v)),2.);
        c+=warm*.29*smoothstep(.89,.99,cos(r.y*35.+r.x*4.));
    }
    if(mat==2) c+=warm*a*.34*max(0.,dot(-n,l));
    colour=vec4(c*alpha,alpha);
}
)GLSL";
struct Store { unsigned buffer=0,texture=0; };
template<class GL> void release(GL& api,Store& obj) {
    if (obj.buffer) api.DeleteBuffers(1,&obj.buffer);
    if (obj.texture) api.DeleteTextures(1,&obj.texture);
    obj={};
}
template<class GL> void draw(GL& api,Store& obj,unsigned programId,unsigned vao,Work& art,const float* rows,Point eye,float power,float day,float time) {
    if (!art.count) return;
    if (!obj.buffer) {
        api.CreateBuffers(1,&obj.buffer);
        api.NamedBufferData(obj.buffer,sizeof art.v,nullptr,0x88e8);
        api.CreateTextures(0x0de1,1,&obj.texture);
        api.TextureStorage2D(obj.texture,8,0x8229,128,128);
        uint8_t texels[128*128];
        unsigned seed=1936;
        for(auto& q : texels) { seed=seed*1664525u+1013904223u; q=uint8_t(seed>>24); }
        api.TextureSubImage2D(obj.texture,0,0,0,128,128,0x1903,0x1401,texels);
        api.GenerateTextureMipmap(obj.texture);
        api.TextureParameteri(obj.texture,0x2801,0x2703);
    }
    api.NamedBufferSubData(obj.buffer,0,sizeof(parlour::Vertex)*art.count,art.v);
    api.BindBufferBase(0x90d2,7,obj.buffer);
    api.BindTextureUnit(86,obj.texture); api.BindSampler(86,0);
    api.BindVertexArray(vao);
    api.UseProgram(programId);
    const float e[]={eye.x,eye.y,eye.z,0},lamp[]={power,day,time,0};
    api.ProgramUniform4fv(programId,0,4,rows);
    api.ProgramUniform4fv(programId,4,1,e);
    api.ProgramUniform4fv(programId,5,1,lamp);
    api.Enable(0x0b71); api.DepthFunc(0x0203); api.Disable(0x0b44);
    api.DepthMask(1); api.Disable(0x0be2);
    api.DrawArraysInstanced(4,0,art.opaque,1);
    api.DepthMask(0); api.Enable(0x0be2); api.BlendFuncSeparate(1,0x0303,0,1);
    api.DrawArraysInstanced(4,art.opaque,art.count-art.opaque,1);
    api.DepthMask(1); api.Disable(0x0be2);
    api.BindBufferBase(0x90d2,7,0); api.BindTextureUnit(86,0);
}
#ifndef PARLOUR_VIEW
Store fittings;
void paint(const View& v,const double* cam) {
    if (!st.p_ices) return;
    const auto q=parlour::read();
    if (!q.s) return;
    static Work art;
    const float time=float(std::fmod(v.seconds,3600.)),c=q.c,s=q.s;
    auto send=[&](Point origin,float light) {
        const float x=float(origin.x-cam[0]),y=float(cam[1]-origin.y),z=float(origin.z-cam[2]);
        const float local[3][4]={{-434*s,0,434*c,x},{0,-434,0,y},{434*c,0,434*s,z}};
        float rows[4][4]={};
        for(int i=0;i<4;++i) {
            rows[i][3]=v.proj[12+i];
            for(int j=0;j<4;++j) for(int k=0;k<3;++k) for(int l=0;l<3;++l)
                rows[i][j]+=v.proj[k*4+i]*v.rows[k*4+l]*local[l][j];
        }
        Point eye={(s*x-c*z)/434,y/434,(-c*x-s*z)/434};
        draw(gl,fittings,st.p_ices,st.vao[2],art,rows[0],eye,light,1-v.night,time);
        art.count=art.opaque=0;
    };
    const auto centre=q.origin+Point{c*(-1.56f)-s*2.6f,1,s*(-1.56f)+c*2.6f}*434;
    const bool nearShop=std::hypot(centre.x-cam[0],centre.z-cam[2])<22*434;
    if (nearShop) {
        if(q.set) { art.marble(); art.theatre(q.tray,time); }
        art.opaque=art.count;
        art.vapour({1.19f,.84f,-1.35f},time);
        send(centre,q.lamps);
        const auto shelf=q.origin+Point{-1.66f*c-8.055f*s,1.45f,-1.66f*s+8.055f*c}*434;
        art.angle=-tau*.25f;
        art.gramophone(q.disc);
        art.angle=0;
        art.opaque=art.count;
        send(shelf,q.lamps);
    }
    if (q.visible) {
        art.snack(q.serving);
        art.opaque=art.count;
        if(q.serving.hot) art.vapour({0,.08f,0},time);
        send(q.food,nearShop?q.lamps:.45f);
    }
}
#endif
}
