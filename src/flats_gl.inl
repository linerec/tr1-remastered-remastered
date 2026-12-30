// Included by city_gl.cpp. The two programs share the town's frame
// and lamps. No variants added to the lighting of streets.
namespace flats_gl {
struct Painter {
    flats::Bed bed;
    GLuint terrain=0,life=0,array=0,data[5]={},prints=0;
    int pools=0;
    int count=0;
    void (__stdcall* query)(GLenum,GLuint,GLint*)=nullptr;
    void (__stdcall* active)(GLenum)=nullptr;
    void (__stdcall* bind)(GLenum,GLuint)=nullptr;
    void (__stdcall* draw)(GLenum,GLsizei,GLenum,const void*,GLsizei)=nullptr;
    float ages[96]={};
    int minute=-1;
} sea;
struct Units {
    static constexpr GLuint ids[]={51,73,74,75,76,77,78,79,102,103,104,105,110};
    static constexpr GLuint slots[]={18,19,43,44,45,46};
    GLint tex[13],samp[13],buffers[6],block,ubo,ssbo,active;
    GLenum target(int i) const {return !i || i==7 ? ARRAY2D : i<7 || i==12 ? 0x806F : TEX2D;}
    Units() {
        gl.GetIntegerv(0x84E0,&active);
        gl.GetIntegerv(0x8A28,&ubo); gl.GetIntegerv(0x90D3,&ssbo);
        sea.query(0x8A28,8,&block);
        for(int i=0;i<6;i++) sea.query(0x90D3,slots[i],buffers+i);
        for(int i=0;i<13;i++) {
            sea.query(target(i)==ARRAY2D ? 0x8C1D : target(i)==TEX2D ? 0x8069 : 0x806A,ids[i],tex+i);
            sea.query(0x8919,ids[i],samp+i);
        }
    }
    ~Units() {
        for(int i=0;i<13;i++) {
            sea.active(0x84C0+ids[i]); sea.bind(target(i),tex[i]); gl.BindSampler(ids[i],samp[i]);
        }
        sea.active(active);
        for(int i=0;i<6;i++) gl.BindBufferBase(SSBO,slots[i],buffers[i]);
        gl.BindBufferBase(UBO,8,block); gl.BindBuffer(UBO,ubo); gl.BindBuffer(SSBO,ssbo);
    }
};
void make(GLuint& id,const char* vs,const char* fs,const char* name) {
    program(id,{shader(0x8B31,{glsl::head,vs},name),
        shader(0x8B30,{glsl::head,CLOUDS_READ,CITY_HEAVENS,litter_gl::lightBase,flats::lighting,fs},name)},name);
}
void start(Loader load) {
    auto& a=sea;
    if(!a.bed.read(st.file)) return;
    a.query=reinterpret_cast<decltype(a.query)>(load("glGetIntegeri_v"));
    a.active=reinterpret_cast<decltype(a.active)>(load("glActiveTexture"));
    a.bind=reinterpret_cast<decltype(a.bind)>(load("glBindTexture"));
    a.draw=reinterpret_cast<decltype(a.draw)>(load("glDrawElementsInstanced"));
    if(!a.active || !a.query || !a.bind || !a.draw) { log("flats: missing entry point"); return; }
    Keep keep; Units units;
    make(a.terrain,flats::vertex,flats::fragment,"flats");
    if(!made.settle({&a.terrain})) { a.terrain=0; log("flats: shader refused"); return; }
    std::vector<flats::Corner> v;
    std::vector<unsigned> t;
    flats::form(a.bed,v,t);
    a.count=int(t.size());
    a.data[0]=buffer(v.data(),v.size()*sizeof(v[0]));
    a.data[1]=buffer(t.data(),t.size()*4);
    // Reuse the same corners for the still surface inside the hollows.
    std::vector<unsigned> pools;
    for(size_t i=0;i<t.size();i+=3)
        if(v[t[i]].p[3]+v[t[i+1]].p[3]+v[t[i+2]].p[3]>.005f)
            pools.insert(pools.end(),t.begin()+i,t.begin()+i+3);
    a.data[4]=buffer(pools.data(),pools.size()*4);
    a.pools=int(pools.size());
    gl.CreateVertexArrays(1,&a.array);
    gl.VertexArrayElementBuffer(a.array,a.data[1]);
    gl.CreateTextures(TEX2D,1,&a.prints);
    gl.TextureStorage2D(a.prints,1,0x8814,flats::across,flats::along);
    for(GLenum e:{0x2801u,0x2800u}) gl.TextureParameteri(a.prints,e,0x2600);
    if(shore::open(st.file)) {
        make(a.life,shore::vertex,shore::fragment,"shore life");
        if(made.settle({&a.life})) {
            size_t bytes;
            auto model=st.file.get<unsigned char>("SHLF",bytes);
            a.data[2]=buffer(model,bytes);
            a.data[3]=buffer(nullptr,512*sizeof(shore::Instance),DYNAMIC);
        } else a.life=0;
    }
    log("flats: %d triangles",a.count/3);
}
void paint(const FrameBlock& f,int day) {
    auto& a=sea;
    if(!a.terrain || f.cam[0]<180*1024 || f.cam[2]>280*1024 || f.cam[2]<-150*1024 || !st.art) return;
    Keep keep; Units units;
    gl.Disable(CULL); gl.Disable(BLEND); gl.Disable(OFFSET);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1);
    gl.BindBufferBase(UBO,8,st.frame);
    gl.BindBufferBase(SSBO,18,st.lamps); gl.BindBufferBase(SSBO,19,st.lit);
    gl.BindBufferBase(SSBO,43,a.data[0]);
    for(GLuint u:{51u,79u,105u}) {
        gl.BindTextureUnit(u,u==51 ? st.shadow : u==79 ? st.art : a.prints);
        gl.BindSampler(u,0);
    }
    for(int i=0;i<6;i++) if(st.bounce[i]) {
        gl.BindTextureUnit(73+i,st.bounce[i]); gl.BindSampler(73+i,0);
    }
    const int minute=day*1440+int(f.hour[3]*60);
    if(minute!=a.minute) { flats::exposure(a.ages,day,f.hour[3]); a.minute=minute; }
    const auto* pressed=flats::marks(f.cam[3]);
    if(f.body_at[3]>0) for(int i:{0,1}) {
        const float* heel=f.body[9+i*6],*toe=f.body[11+i*6];
        float x=f.cam[0]+toe[0],z=f.cam[2]+toe[2];
        static float prev[2][2];
        if(std::abs(a.bed.shore.at(x,z)-f.cam[1]-toe[1])<47 && std::hypot(x-prev[i][0],z-prev[i][1])>145) {
            float yaw=atan2f(toe[0]-heel[0],toe[2]-heel[2]);
            flats::step(x-37*sinf(yaw),z-37*cosf(yaw),yaw,f.cam[3]);
            prev[i][0]=x; prev[i][1]=z;
        }
    }
    const float info[]={tide::now(),149.f,0,0};
    shore::View view{day,f.hour[3],f.cam[3],info[0],{f.cam[0],f.cam[1],f.cam[2]},
        {f.cam[0]+f.body[11][0],f.cam[1]+f.body[11][1],f.cam[2]+f.body[11][2]},f.sun[0],f.sun[2],{},0};
    if(!f.body_at[3]) view.her={0,0,0};
    const auto* life=a.life ? &shore::gather(a.bed,view) : nullptr;
    gl.TextureSubImage2D(a.prints,0,0,0,flats::across,flats::along,0x1908,0x1406,pressed);
    gl.BindVertexArray(a.array);
    gl.UseProgram(a.terrain); clouds::bind(a.terrain);
    gl.ProgramUniform4fv(a.terrain,0,1,info);
    gl.ProgramUniform4fv(a.terrain,1,24,a.ages);
    gl.Enable(BLEND); gl.BlendFuncSeparate(0x0302,0x0303,0,1);      // (along the town's own sand it comes in softly)
    a.draw(TRIS,a.count,U32,nullptr,1);
    gl.Disable(BLEND);
    if(life) {
        gl.UseProgram(a.life); clouds::bind(a.life);
        gl.BindBufferBase(SSBO,44,a.data[2]); gl.BindBufferBase(SSBO,45,a.data[3]);
    }
    if(life) for(auto& g:*life) if(!g.members.empty()) {
        const float kind[]={float(!std::strcmp(g.row.name,"dinghy")),0,0,0};
        gl.ProgramUniform4fv(a.life,0,1,kind);
        for(size_t i=0;i<g.members.size();i+=512) {
            int n=int((std::min)(size_t(512),g.members.size()-i));
            gl.NamedBufferSubData(a.data[3],0,n*sizeof(shore::Instance),&g.members[i]);
            gl.DrawArraysInstanced(TRIS,g.row.first,g.row.count,n);
        }
    }
    if(a.pools) {
        gl.UseProgram(a.terrain); clouds::bind(a.terrain);
        gl.VertexArrayElementBuffer(a.array,a.data[4]);
        const float wet[]={info[0],info[1],1,0};
        gl.ProgramUniform4fv(a.terrain,0,1,wet);
        gl.DepthMask(0); gl.Enable(BLEND);
        gl.BlendFuncSeparate(0x0302,0x0303,0,1);
        a.draw(TRIS,a.pools,U32,nullptr,1);
        gl.VertexArrayElementBuffer(a.array,a.data[1]);
    }
}
void shut() {
    shore::close();
    gl.DeleteBuffers(5,sea.data);
    gl.DeleteVertexArrays(1,&sea.array);
    gl.DeleteTextures(1,&sea.prints);
    sea=Painter{};
}
}
