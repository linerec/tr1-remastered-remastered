// Included by city_gl.cpp. The town's own lighting programs stay unchanged.
namespace litter_gl {
namespace {
#include "litter_shaders.inl"
struct Painter {
    GLuint bed=0,twig=0,array=0,maps[5]={},stamp[4]={};
    std::vector<unsigned> rings;
    bool hidden=false,profile=false,measured=false;
    void (__stdcall* query)(GLenum,GLuint,GLint*)=nullptr;
    void (__stdcall* palette)(GLuint,GLuint,GLenum*)=nullptr;
    void (__stdcall* unit)(GLenum)=nullptr;
    void (__stdcall* bind)(GLenum,GLuint)=nullptr;
    float upload[litter::width*litter::width];
};
Painter painter;
struct Bindings {
    Keep keep;
    GLint activeUnit,ubo,ssbo,block,lampBuf,litBuf;
    static constexpr GLuint units[]={111,112,113,114,115,116,51,102,103,104,110};
    GLint sampler[11],texture[11];
    explicit Bindings(Painter& p) {
        gl.GetIntegerv(0x84E0,&activeUnit);
        gl.GetIntegerv(0x8A28,&ubo); gl.GetIntegerv(0x90D3,&ssbo);
        p.query(0x8A28,8,&block); p.query(0x90D3,18,&lampBuf); p.query(0x90D3,19,&litBuf);
        gl.BindBufferBase(UBO,8,st.frame);
        gl.BindBufferBase(SSBO,18,st.lamps); gl.BindBufferBase(SSBO,19,st.lit);
        for (int i=0;i<11;i++) {
            GLuint u=units[i];
            p.query(0x8919,u,&sampler[i]);
            p.query(i==10 ? 0x806A : i==2 || i==3 || i==6 ? 0x8C1D : 0x8069,u,&texture[i]);
            if (i>6) continue;
            gl.BindTextureUnit(u,i==6 ? st.shadow : i==5 ? st.was[1] : p.maps[i]);
            gl.BindSampler(u,0);
        }
        for (GLenum e:{CULL,BLEND,OFFSET,SCISSOR,STENCIL,DEPTH}) gl.Disable(e);
        gl.DepthMask(0);
        gl.BindVertexArray(p.array);
    }
    ~Bindings() {
        auto& p=painter;
        for (int i=0;i<11;i++) {
            p.unit(0x84C0+units[i]);
            p.bind(i==10 ? 0x806F : i==2 || i==3 || i==6 ? ARRAY2D : TEX2D,texture[i]);
            gl.BindSampler(units[i],sampler[i]);
        }
        p.unit(activeUnit);
        gl.BindBufferBase(UBO,8,block); gl.BindBuffer(UBO,ubo);
        gl.BindBufferBase(SSBO,18,lampBuf); gl.BindBufferBase(SSBO,19,litBuf);
        gl.BindBuffer(SSBO,ssbo);
    }
};
void filter(GLuint t,bool page=false) {
    gl.TextureParameteri(t,0x2801,page ? 0x2703 : 0x2601);
    gl.TextureParameteri(t,0x2800,0x2601);
    for (GLenum e:{0x2802u,0x2803u}) gl.TextureParameteri(t,e,page ? 0x2901 : 0x812F);
    if (page) gl.GenerateTextureMipmap(t);
}
}
void start(const wchar_t* folder,Loader load) {
    auto& p=painter;
    FILE* file=nullptr;
    if (_wfopen_s(&file,(std::wstring(folder)+L"\\litter.map").c_str(),L"rb")) return;
    litter::Atlas data;
    bool ok=data.read(file);
    fclose(file);
    if (!ok) { log("leaves: refused litter.map"); return; }
    p.query=reinterpret_cast<decltype(p.query)>(load("glGetIntegeri_v"));
    if (st.rate) p.palette=reinterpret_cast<decltype(p.palette)>(load("glGetShadingRateImagePaletteNV"));
    p.unit=reinterpret_cast<decltype(p.unit)>(load("glActiveTexture"));
    p.bind=reinterpret_cast<decltype(p.bind)>(load("glBindTexture"));
    if (!p.query || !p.unit || !p.bind) return;
    auto vs=shader(0x8B31,{glsl::head,bedVS},"litter");
    auto fs=shader(0x8B30,{glsl::head,CLOUDS_READ,coverCode,lightBase,lightCode,bedFS},"litter");
    program(p.bed,{vs,fs},"litter");
    vs=shader(0x8B31,{glsl::head,coverCode,twigVS},"curled leaves");
    fs=shader(0x8B30,{glsl::head,CLOUDS_READ,coverCode,lightBase,lightCode,twigFS},"curled leaves");
    program(p.twig,{vs,fs},"curled leaves");
    if (!made.settle({&p.bed,&p.twig})) { log("leaves: shaders refused"); return; }
    gl.CreateVertexArrays(1,&p.array);
    auto* t=p.maps;
    gl.CreateTextures(TEX2D,2,t);
    gl.CreateTextures(ARRAY2D,2,t+2);
    gl.CreateTextures(TEX2D,1,t+4);
    for (int i=0;i<2;i++) {
        int n=i ? 1024 : 2048;
        gl.TextureStorage2D(t[i],1,0x8058,n,n);
        gl.TextureSubImage2D(t[i],0,0,0,n,n,0x1908,0x1401,data.cells.data()+i*2048*2048);
    }
    gl.TextureStorage3D(t[2],1,0x822E,1025,1025,2);
    gl.TextureSubImage3D(t[2],0,0,0,0,1025,1025,2,0x1903,0x1406,data.ground.data());
    gl.TextureStorage3D(t[3],10,0x8058,1024,1024,6);
    gl.TextureSubImage3D(t[3],0,0,0,0,1024,1024,6,0x1908,0x1401,data.art.data());
    gl.TextureStorage2D(t[4],1,0x822D,litter::width,litter::width);
    for (int i=0;i<5;i++) filter(t[i],i==3);
    size_t count=0,bytes=0;
    const auto* row=st.file.get<Thing>("THNG",count);
    const char* names=st.file.get<char>("PNAM",bytes);
    unsigned id=st.file.first_prop;
    for (size_t at=0;names && at<bytes;++id) {
        size_t len=strnlen(names+at,bytes-at);
        if (len>=12 && !memcmp(names+at,"tree_litter_",12))
            for (unsigned j=0;j<count;j++) if (row[j].mesh==id) p.rings.push_back(j);
        at+=len+1;
    }
    litter::open(data);
    p.profile=litter::profile;
    if (p.profile) gl.GenQueries(4,p.stamp);
    log("leaves: %zu rings, 12 heaps",p.rings.size());
}
void shut() {
    auto& p=painter;
    litter::close();
    if (!p.array) return;
    gl.DeleteTextures(5,p.maps);
    gl.DeleteVertexArrays(1,&p.array);
    if (p.profile) gl.DeleteQueries(4,p.stamp);
    p.rings.clear(); p.array=0; p.hidden=p.measured=false;
}
bool prepare(const View& v) {
    auto& p=painter;
    if (!p.array || st.film || of_whom!=two || st.asleep || v.only) return false;
    bool show=litter::begin(v.day,v.snow,(std::max)(v.wet,v.rain),(.9f-year::degrees(v.day,v.hour))*.48f);
    bool replace=show || litter::buried;
    if (replace!=p.hidden) {
        for (auto i:p.rings) hide(i,replace);
        p.hidden=replace;
    }
    return show && !v.under;
}
void paint(const View& v,const FrameBlock& b,const double* cam,const Keep& outer) {
    auto& p=painter;
    if (p.profile) {
        if (p.measured) {
            GLuint64 time[4];
            for (int i=0;i<4;i++) gl.GetQueryObjectui64v(p.stamp[i],0x8866,&time[i]);
            printf("leaves_ms %.5f %.5f %.5f error %x\n",double(time[1]-time[0])*1e-6,
                   double(time[2]-time[1])*1e-6,double(time[3]-time[2])*1e-6,gl.GetError());
        }
        gl.QueryCounter(p.stamp[0],0x8E28);
    }
    keep_picture(GLuint(outer.fb),outer.view,b,cam,true);
    if (!st.was[1] || st.was_never) return;
    litter::Frame f;
    litter::frame(b.cam[0],b.cam[2],v.seconds,v.wind,b.breeze[0],b.breeze[2],f,p.upload);
    Bindings save(p);
    if (f.upload) gl.TextureSubImage2D(p.maps[4],0,0,0,litter::width,litter::width,0x1903,0x1406,p.upload);
    auto use=[&](GLuint id) {
        gl.UseProgram(id);
        clouds::bind(id);
        gl.ProgramUniform4fv(id,0,1,&f.ox);
        gl.ProgramUniform4fv(id,1,1,&f.old);
    };
    if (p.profile) gl.QueryCounter(p.stamp[1],0x8E28);
    use(p.bed);
    const float area[]={float(outer.view[0]),float(outer.view[1]),b.port[2],b.port[3]};
    gl.ProgramUniform4fv(p.bed,3,1,area);
    gl.ProgramUniform4fv(p.bed,2,1,&f.heap.x);
    // At 2160 lines shade the carpet at 1080. Keep folds and shadows at native resolution.
    bool coarseBed=p.palette && st.rate && outer.view[3]>=2160;
    GLint oldRate=0;
    GLenum oldEntry=0, four=0x9568;
    bool wasOn=false;
    if (coarseBed) {
        wasOn=gl.IsEnabled(RATE)!=0;
        gl.GetIntegerv(0x955B,&oldRate);
        p.palette(0,0,&oldEntry);
        gl.BindShadingRateImageNV(st.rate);
        gl.ShadingRateImagePaletteNV(0,0,1,&four);
        gl.Enable(RATE);
    }
    gl.DrawArraysInstanced(TRIS,0,3,1);
    if (coarseBed) {
        if (!wasOn) gl.Disable(RATE);
        gl.BindShadingRateImageNV(oldRate);
        gl.ShadingRateImagePaletteNV(0,0,1,&oldEntry);
    }
    if (p.profile) gl.QueryCounter(p.stamp[2],0x8E28);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203);
    use(p.twig);
    gl.ProgramUniform4fv(p.twig,2,1,&f.heap.x);
    if (f.count) gl.ProgramUniform4fv(p.twig,4,3*f.count,&f.kicks[0].x);
    auto group=[&](int mode,int n,float spacing,int count=0) {
        const float a[]={float(n),float(mode),spacing,n*spacing*.49f};
        gl.ProgramUniform4fv(p.twig,76,1,a);
        gl.DrawArraysInstanced(0x0005,0,mode==1 || mode==4 ? 6 : 12,count ? count : n*n);
    };
    // 134^2 + 26^2 + 24*64 + 2400 + 512 = 23080 including the pile.
    int tier=v.give>=2 ? 1 : v.quality;
    int n=tier>=3 ? 134 : tier==2 ? 112 : 80;
    float spacing=tier>=2 ? 93.f : 113.f;
    if (tier>=2) {
        gl.Enable(BLEND); gl.BlendFuncSeparate(0x0302,0x0303,0,1);
        group(1,64,spacing);
        gl.Disable(BLEND);
    }
    gl.DepthMask(1);
    if (tier>0) { group(0,n,spacing); group(2,26,493); }
    if (f.count) group(3,1,1,f.count*64);
    for (int i=f.count-1;i>=0;i--) if (f.kicks[i].radius>500) {
        group(5,1,float(i),512);
        break;
    }
    if (f.heap.height>0) group(4,1,1,2400);
    if (p.profile) { gl.QueryCounter(p.stamp[3],0x8E28); p.measured=true; }
}
}
