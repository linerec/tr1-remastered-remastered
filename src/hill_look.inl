// Inside city_gl.cpp. Share the town's frame and shadow maps, never its light program.
namespace hillside {
namespace {
#include "hill_look_shaders.inl"
using hill_look::Ground;
using hill_look::Header;
using hill_look::Tree;
using hill_look::Vertex;
using hill_look::Tile;
using hill_look::Crest;
using hill_look::Data;
using hill_look::side;
using hill_look::pixels;
using hill_look::models;
enum Pass { Land, Distant, NearTree, Blades, Brook, Cast, Passes };
struct Batch { unsigned count, instances, first, offset; };
struct Wood {
    float x,z;
    unsigned start,end;
    hill_look::Grove sphere;
    Batch cards;
};
struct Draw {
    GLuint programs[Passes]={}, arrays[Passes]={}, maps[6]={}, buffers[7]={};
    GLuint above=0, stamps[64]={};
    unsigned shadows[8]={};
    double shadowMs=0;
    float low[64][64],high[64][64];
    unsigned frame=0;
    Ground ground;
    float layers[8]={};
    Header head={};
    std::vector<Batch> groups,nearby,cards;
    std::vector<Wood> woods;
    void (__stdcall* multi)(GLenum,const void*,GLsizei,GLsizei)=nullptr;
    void (__stdcall* indexed)(GLenum,GLsizei,GLenum,const void*,GLsizei)=nullptr;
    void (__stdcall* query)(GLenum,GLuint,GLint*)=nullptr;
    void (__stdcall* active)(GLenum)=nullptr;
    void (__stdcall* bind)(GLenum,GLuint)=nullptr;
};
Draw m;

// Only replace the array target, leaving other texture targets on the same unit alone.
struct Bindings {
    Keep save;
    GLint active,ubo,block,sampler[11],texture[11];
    int n;
    static constexpr GLuint units[]={92,95,90,91,48,49,51,80,85,93,94};     // the first two also for the shadows
    explicit Bindings(bool shadow,GLuint frame):n(shadow ? 2 : 11) {
        gl.GetIntegerv(0x84E0,&active);
        gl.GetIntegerv(0x8A28,&ubo);
        m.query(0x8A28,8,&block);
        gl.BindBufferBase(UBO,8,frame);
        const GLuint tex[]={m.maps[2],m.maps[5],m.maps[0],m.maps[1],st.colour,st.shape,st.shadow,st.dirt,st.shadow,m.maps[3],m.maps[4]};
        for (int i=0;i<n;++i) {
            GLuint u=units[i];
            m.query(0x8919,u,&sampler[i]);
            m.query(0x8C1D,u,&texture[i]);
            m.active(0x84C0+u);
            m.bind(ARRAY2D,tex[i]);
            gl.BindSampler(u,u==85 ? st.shadow_raw : 0);
        }
        m.active(active);
        gl.Disable(CULL); gl.Disable(BLEND); gl.Disable(SCISSOR); gl.Disable(STENCIL);
        gl.Enable(DEPTH); gl.DepthMask(1); gl.DepthFunc(0x0203);
        if (shadow) { gl.Enable(OFFSET); gl.PolygonOffset(1,1); }
        else gl.Disable(OFFSET);
    }
    ~Bindings() {
        for (int i=0;i<n;++i) {
            m.active(0x84C0+units[i]);
            m.bind(ARRAY2D,texture[i]);
            gl.BindSampler(units[i],sampler[i]);
        }
        m.active(active);
        gl.BindBufferBase(UBO,8,block);
        gl.BindBuffer(UBO,ubo);
    }
};

void choose(int pass,const float* cast=nullptr) {
    GLuint program_=m.programs[pass];
    gl.UseProgram(program_);
    gl.BindVertexArray(m.arrays[pass]); if (pass!=Cast) clouds::bind(program_);
    if (pass==Land || pass==NearTree || pass==Brook) gl.ProgramUniform4fv(program_,1,pass==Brook ? 1 : 2,m.layers);
    if (pass==Land || pass==NearTree || pass==Distant || pass==Cast) {
        const float zero[]={st.origin[0]!=0. ? 1.f : 0.f,0,0,0};
        gl.ProgramUniform4fv(program_,0,1,cast ? cast : zero);
    }
}

void attribute(GLuint array,GLuint slot,GLuint binding,int n,unsigned offset) {
    gl.EnableVertexArrayAttrib(array,slot);
    gl.VertexArrayAttribBinding(array,slot,binding);
    gl.VertexArrayAttribIFormat(array,slot,n,U32,offset);
}
void map(unsigned id,int width,int depth,const void* p,int levels,bool round=false,GLenum form=0) {
    GLuint t=m.maps[id];
    gl.TextureStorage3D(t,levels,form ? form : id ? 0x8058 : 0x822E,width,width,depth);
    gl.TextureSubImage3D(t,0,0,0,0,width,width,depth,id ? 0x1908 : 0x1903,id ? 0x1401 : 0x1406,p);
    gl.TextureParameteri(t,0x2801,levels>1 ? 0x2703 : 0x2601);
    gl.TextureParameteri(t,0x2800,0x2601);
    for (GLenum e:{0x2802u,0x2803u}) gl.TextureParameteri(t,e,round ? 0x2901 : 0x812F);
    if (round) gl.TextureParameteri(t,0x84FE,8);                 // seen along the ground
    if (levels>1) gl.GenerateTextureMipmap(t);
}
} // namespace

void shut() {
    if (m.arrays[0]) {
        gl.DeleteVertexArrays(Passes,m.arrays);
        gl.DeleteTextures(6,m.maps);
        gl.DeleteBuffers(7,m.buffers);
        if (m.stamps[0]) gl.DeleteQueries(64,m.stamps);
    }
    m.woods.clear(); m.groups.clear(); m.nearby.clear(); m.cards.clear();
    m.arrays[0]=0;
}

void start(const wchar_t* folder,Loader load) {
    if (!st.hill.samples) return;
    FILE* f=nullptr;
    if (_wfopen_s(&f,(std::wstring(folder)+L"\\hill.look").c_str(),L"rb")) { log("hill: no hill.look"); return; }
    Data data;
    bool ok=data.read(f,st.hill);
    fclose(f);
    if (!ok) { log("hill: refused hill.look (size, version, or different land)"); return; }
    m.multi=reinterpret_cast<decltype(m.multi)>(load("glMultiDrawArraysIndirect"));
    m.indexed=reinterpret_cast<decltype(m.indexed)>(load("glDrawElementsInstanced"));
    m.query=reinterpret_cast<decltype(m.query)>(load("glGetIntegeri_v"));
    m.active=reinterpret_cast<decltype(m.active)>(load("glActiveTexture"));
    m.bind=reinterpret_cast<decltype(m.bind)>(load("glBindTexture"));
    if (!m.multi || !m.indexed || !m.query || !m.active || !m.bind) { log("hill: missing GL"); return; }
    const char* parts[]={"#define GROUND\n","#define CARD\n","#define TREE\n","#define GRASS\n","#define FOAM\n","#define CARD\n#define SHADOW\n"};
    for (int i=0;i<Passes;i++) {
        auto vs=shader(0x8B31,{glsl::head,parts[i],hillVS},"hill");
        auto fs=shader(0x8B30,{glsl::head,parts[i],CLOUDS_READ,hillFS},"hill");
        program(m.programs[i],{vs,fs},"hill");
    }
    program(m.above,{shader(0x8B31,{glsl::head,hillPlanVS},"hill from above"),shader(0x8B30,{glsl::head,hillPlanFS},"hill from above")},"hill from above");
    auto* p=m.programs;
    if (!made.settle({p,p+1,p+2,p+3,p+4,p+5,&m.above})) { log("hill: shaders refused"); return; }
    m.head=data.head;
    for (int i=0;i<6;i++) m.layers[i]=float(m.head.layer[i]);
    m.ground.prepare(data.cover.data());
    // Bounds include every possible intermediate height during a morph.
    for (int x=0;x<64;++x) for (int z=0;z<64;++z) {
        float lo=1.e7f,hi=-1.e7f;
        for (int a=0;a<=16;++a) for (int b=0;b<=16;++b) {
            float h=data.heights[(16*x+a)*side+z*16+b];
            lo=(std::min)(lo,h); hi=(std::max)(hi,h);
        }
        m.low[x][z]=lo; m.high[x][z]=hi;
    }
    gl.CreateTextures(ARRAY2D,6,m.maps);
    hill_look::add_canopy(data.heights,data.trees);
    map(0,side,2,data.heights.data(),1);
    map(1,side,4,data.cover.data(),11);
    map(2,pixels,m.head.cards,data.pictures.data(),10);
    map(3,m.head.tile,m.head.tiles,data.ground.data(),11,true,0x8C43);
    map(4,m.head.tile,m.head.tiles,hill_look::slopes(data.ground,m.head.tile,m.head.tiles).data(),11,true);
    map(5,m.head.plant,m.head.plants,data.sprigs.data(),8,false,0x8C43);
    unsigned first[models]={};
    for (int i=1;i<models;i++) first[i]=first[i-1]+m.head.count[i-1];
    for (unsigned i=0;i<m.head.trees;) {
        const auto& t=data.trees[i];
        const float x=(floorf(t.x/16384)+.5f)*16384,z=(floorf(t.z/16384)+.5f)*16384;
        unsigned from=unsigned(m.groups.size()),baseTree=i;
        while (i<m.head.trees && fabsf(data.trees[i].x-x)<=8192 && fabsf(data.trees[i].z-z)<=8192) {
            const unsigned id=unsigned(data.trees[i].model),begin=i++;
            while (i<m.head.trees && data.trees[i].model==id &&
                   fabsf(data.trees[i].x-x)<=8192 && fabsf(data.trees[i].z-z)<=8192) ++i;
            m.groups.push_back({m.head.count[id],i-begin,first[id],begin});
        }
        m.woods.push_back({x,z,from,unsigned(m.groups.size()),hill_look::bounds(&t,i-baseTree),{6,i-baseTree,0,baseTree}});
    }
    m.nearby.resize(m.groups.size());
    m.cards.resize(m.woods.size());
    unsigned indices[16*16*6],k=0;
    for (unsigned z=0;z<16;++z) for (unsigned x=0;x<16;++x)
        for (unsigned a:{0u,1u,18u,0u,18u,17u}) indices[k++]=z*17+x+a;
    gl.CreateVertexArrays(Passes,m.arrays);
    gl.CreateBuffers(7,m.buffers);
    auto* b=m.buffers;
    gl.NamedBufferData(b[0],sizeof indices,indices,STATIC);
    gl.NamedBufferData(b[1],sizeof m.ground.tiles,nullptr,DYNAMIC);
    gl.NamedBufferData(b[2],sizeof(Tree)*m.head.trees,data.trees.data(),STATIC);
    gl.NamedBufferData(b[3],sizeof(Vertex)*m.head.vertices,data.vertices.data(),STATIC);
    gl.NamedBufferData(b[4],sizeof(Batch)*m.groups.size(),nullptr,DYNAMIC);
    gl.NamedBufferData(b[5],sizeof(Crest)*m.head.foam,data.foam.data(),STATIC);
    auto* a=m.arrays;
    gl.VertexArrayElementBuffer(a[Land],b[0]);
    gl.VertexArrayVertexBuffer(a[Land],1,b[1],0,sizeof(Tile));
    gl.VertexArrayBindingDivisor(a[Land],1,1);
    attribute(a[Land],3,1,3,0);
    for (int i:{Distant,NearTree,Cast}) {
        gl.VertexArrayVertexBuffer(a[i],1,b[2],0,sizeof(Tree));
        gl.VertexArrayBindingDivisor(a[i],1,1);
        attribute(a[i],3,1,4,0); attribute(a[i],4,1,4,16);
    }
    gl.VertexArrayVertexBuffer(a[NearTree],0,b[3],0,sizeof(Vertex));
    attribute(a[NearTree],0,0,4,0); attribute(a[NearTree],1,0,4,16); attribute(a[NearTree],2,0,1,32);
    gl.VertexArrayVertexBuffer(a[Brook],0,b[5],0,sizeof(Crest));
    attribute(a[Brook],0,0,3,0); attribute(a[Brook],1,0,3,12);
#ifdef HILL_PROFILE
    gl.GenQueries(64,m.stamps); m.frame=0;
    memset(m.shadows,0,sizeof m.shadows); m.shadowMs=0;
#endif
    log("hill: %u trees in %zu cells, %u wood triangles",m.head.trees,m.woods.size(),m.head.vertices/3);
}

// Into the town's map of heights and colours for the light that is thrown back.
void from_above() {
    if (!m.arrays[0] || !m.above) return;
    gl.BindTextureUnit(90,m.maps[0]); gl.BindSampler(90,0);
    gl.BindTextureUnit(91,m.maps[1]); gl.BindSampler(91,0);
    gl.UseProgram(m.above);
    gl.BindVertexArray(m.arrays[0]);
    gl.DrawArraysInstanced(TRIS,0,6,1);
}

// The stone of the crags, for the cliffs of the country round it: the layer, or none.
float rock_tile(GLuint& tiles) {
    tiles=m.arrays[0] ? m.maps[3] : 0;
    return m.arrays[0] ? 7.f : -1.f;
}

// Adjacent visible cells share an indirect command. The instance offset
// indexes the existing immutable array, no per-frame tree uploads.
void append(int& count,const Batch& b) {
    if (count && m.cards[count-1].offset+m.cards[count-1].instances==b.offset)
        m.cards[count-1].instances+=b.instances;
    else m.cards[count++]=b;
}
void submit(int n,const Batch* commands) {
    gl.NamedBufferData(m.buffers[4],n*sizeof(Batch),commands,DYNAMIC);
    gl.BindBuffer(INDIRECT,m.buffers[4]);
    m.multi(TRIS,nullptr,n,sizeof(Batch));
}
void cast(const float* at,const FrameBlock& frame) {
    if (!m.arrays[0] || frame.cam[2]+at[2]+at[3]*2+90000<524288) return;
#ifdef HILL_PROFILE
    unsigned i=m.frame%8;
    bool measure=m.shadows[i]<3;
    unsigned q=16+6*i+2*m.shadows[i];
    if (measure) gl.QueryCounter(m.stamps[q],0x8E28);
    auto before=std::chrono::steady_clock::now();
#endif
    {
        int n=0;
        for (const auto& w:m.woods) if (w.sphere.casts(frame.cam,at,frame.light)) append(n,w.cards);
        if (n) {
            Bindings keep(true,st.frame);
            choose(Cast,at);
            submit(n,m.cards.data());
        }
    }
#ifdef HILL_PROFILE
    m.shadowMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
    if (measure) { gl.QueryCounter(m.stamps[q+1],0x8E28); ++m.shadows[i]; }
#endif
}

void paint(const FrameBlock& frame,GLuint block=0) {
    if (!m.arrays[0]) return;
    const float x=frame.cam[0],z=frame.cam[2];
#ifdef HILL_PROFILE
    const int slot=(m.frame++%8)*2;
    // Read the previous picture. The offscreen viewer finishes each one.
    if (m.frame>1) {
        unsigned i=(m.frame-2)%8;
        auto elapsed=[](unsigned q) {
            GLuint64 begin=0,end=0;
            gl.GetQueryObjectui64v(m.stamps[q],0x8866,&begin);
            gl.GetQueryObjectui64v(m.stamps[q+1],0x8866,&end);
            return double(end-begin)*1.e-6;
        };
        double ms=elapsed(2*i);
        for (unsigned j=0;j<m.shadows[i];j++) ms+=elapsed(16+6*i+2*j);
        printf("hill_gpu %.5f casts %u\n",ms,m.shadows[i]);
        m.shadows[i]=0;
    }
    gl.QueryCounter(m.stamps[slot],0x8E28);
    const auto before=std::chrono::steady_clock::now();
#endif
    {
        Bindings keep(false,block ? block : st.frame);
        m.ground.select(x,z);
        // Cull conservatively in camera space, independent of the short
        // native far plane. The final two metres cover horizon curvature.
        const float px=fabsf(frame.proj[0]), py=fabsf(frame.proj[5]);
        const float rx=sqrtf(1+px*px),ry=sqrtf(1+py*py);
        int kept=0;
        for (int k=0;k<m.ground.count;++k) {
            auto t=m.ground.tiles[k];
            float half=t.step*4096;
            float dx=t.x*512+half-x,dz=t.z*512+524288+half-z;
            int a=int(t.x)/16,b=int(t.z)/16;
            float lo=m.low[a][b],hi=m.high[a][b];
            for (int u=0;u<int(t.step) && t.step>1;++u) for (int v=0;v<int(t.step);++v) {
                lo=(std::min)(lo,m.low[a+u][b+v]);
                hi=(std::max)(hi,m.high[a+u][b+v]);
            }
            if (lo< -2538) lo-=16*434;
            float dy=frame.cam[1]-(lo+hi)*.5f;
            auto dot=[&](int row) { auto r=frame.row[row]; return r[0]*dx+r[1]*dy+r[2]*dz; };
            float radius=half*1.415f+(hi-lo)*.5f+868;
            float ahead=-dot(2);
            if (ahead< -radius || fabsf(dot(0))*px>ahead+radius*rx || fabsf(dot(1))*py>ahead+radius*ry) continue;
            m.ground.tiles[kept++]=t;
        }
        m.ground.count=kept;
        if (kept) {
            gl.NamedBufferData(m.buffers[1],m.ground.count*sizeof(Tile),m.ground.tiles,DYNAMIC);
            choose(Land);
            m.indexed(TRIS,16*16*6,U32,nullptr,m.ground.count);
        }
        choose(Brook);
        gl.DrawArraysInstanced(TRIS,0,m.head.foam,1);
        int n=0,farCount=0;
        for (const auto& w:m.woods) {
            const bool nearCell=fabsf(x-w.x)<=31200 && fabsf(z-w.z)<=31200;
            if (frame.proj[8]!=0 || frame.proj[9]!=0 || w.sphere.visible(frame.cam,frame.row,px,py,rx,ry))
                append(farCount,w.cards);
            if (!nearCell) continue;
            for (unsigned i=w.start;i<w.end;++i) m.nearby[n++]=m.groups[i];
        }
        if (n) {
            choose(NearTree);
            submit(n,m.nearby.data());
        }
        if (farCount) {
            choose(Distant);
            submit(farCount,m.cards.data());
        }
        if (z>524288-18000 && z<1048576+18000 && x>-18000 && x<524288+18000) {
            choose(Blades);
            gl.DrawArraysInstanced(TRIS,0,24,144*144);
        }
    }
#ifdef HILL_PROFILE
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
    gl.QueryCounter(m.stamps[slot+1],0x8E28);
    printf("hill_cpu %.5f tiles %d error %x\n",ms+m.shadowMs,m.ground.count,gl.GetError());
    m.shadowMs=0;
#endif
}
// From Home the country can be drawn without the town's draw().
// Fill just the uniforms these programs read. Never reuse yesterday's shadows.
void alone(const View& v) {
    if (!m.arrays[0] || v.under) return;
    FrameBlock b={};
    for (int i=0;i<3;i++) {
        memcpy(b.row[i],v.rows+4*i,12);
        b.cam[i]=float(v.rows[4*i+3]-st.origin[i])*(i==1 ? -1.f : 1.f);
    }
    b.cam[3]=float(fmod(v.seconds,3600.));
    memcpy(b.proj,v.proj,sizeof b.proj);
    memcpy(b.mist,v.mist,sizeof b.mist);
    memcpy(b.fog,v.haze,sizeof b.fog);
    b.air[0]=v.clear; air::law(v.clear,false,b.thin);
    b.hour[0]=v.night; b.hour[1]=v.amber; b.hour[2]=v.lamps; b.hour[3]=v.hour;
    b.wet[0]=v.rain; b.wet[1]=v.wet; b.wet[2]=v.snow;
    b.year[0]=std::clamp((v.cloud-.38f)/.54f,0.f,1.f)*.92f;
    b.year[1]=v.fog; b.year[3]=float(v.day);
    b.bank[0]=1.f/year::in_fret(v.fret,b.cam[0]/1024.f);
    b.bank[1]=v.fret>=1.f ? -1.e9f : year::fret_edge(v.fret)*1024.f;
    b.breeze[0]=-v.from[0]; b.breeze[2]=-v.from[1]; b.breeze[3]=v.wind;
    auto leaves=year::leaves(v.day);
    b.leaf[0]=leaves.many; memcpy(b.leaf+1,leaves.rgb,12);
    sun_of(v.day,b.sun); b.sun[1]*=-1;
    b.sun[3]=(std::max)(0.f,1.f-v.night*1.15f)*v.blaze;
    auto low=twilight::light(v.day,v.hour,(std::max)(v.cloud,v.rain),v.wind,v.fog);
    if (low.weight>0) {
        twilight::put(b.disc,low.disc); b.disc[3]=low.weight;
        twilight::put(b.fill,low.fill); twilight::put(b.side,low.sideLight);
        b.sun[3]=twilight::mix(b.sun[3],low.beam*v.blaze,low.weight);
    }
    gl.NamedBufferData(m.buffers[6],sizeof b,&b,DYNAMIC);
    paint(b,m.buffers[6]);
}
} // namespace hillside
