// JOY swash. Two time layers. Never wait for the driver to return a slot.
namespace {
bool swashEnabled=false,swashOnCard=false;
swash::Sea initialSea={};
struct Bank {
    GLuint tex[2]={},unpack=0;
    void* fence[3]={};
    bool ready=false;
    int layer=0;
    float blend=-1,soak=0;
    void bind() const {
        if (ready) for (int i=0;i<2;i++) {
            gl.BindTextureUnit(89+i,tex[i]);
            gl.BindSampler(89+i,0);
        }
    }
    void close() {
        if (surf::live()) { beach::water_from(nullptr); surf::close(); gl.DeleteTextures(2,tex); }
        if (unpack) {
            beach::water_from(nullptr);
            swash::stop();
            for (auto p:fence) if (p) gl.DeleteSync(p);
            gl.DeleteBuffers(1,&unpack);
            gl.DeleteTextures(2,tex);
        }
        *this=Bank{};
    }
    void open(Loader load) {
        using namespace swash;
        if (!swashEnabled || !st.p_swash) return;
        Grid grid;
        if (!shore(grid,st.file)) return;
        Grid whole(swashOnCard ? broad : 16);
        if (swashOnCard && !shore(whole,st.file,true)) return;
        const auto fields=[&] {
            gl.CreateTextures(ARRAY2D,2,tex);
            for (int i=0;i<2;i++) {
                gl.TextureStorage3D(tex[i],1,i ? 0x8058 : 0x805B,width,rows,2);
                for (GLenum e:{0x2801u,0x2800u}) gl.TextureParameteri(tex[i],e,0x2601);
                for (GLenum e:{0x2802u,0x2803u}) gl.TextureParameteri(tex[i],e,0x812F);
            }
        };
        const auto stand_off=[] {
            // Who stands at the water's edge steps back from the wave that is seen. Wet sand is not water.
            beach::water_from([](float x,float z,float& y) {
                const Water w=swash::at(x,z);
                if (w.valid) y=w.depth>.02f ? w.surface : w.surface-24;
                return w.valid;
            });
        };
        std::string why;
        if (swashOnCard && !surf::open(load,whole,{initialSea.tide,initialSea.storm,initialSea.wind},why)) log("surf: not on the card: %s",why.c_str());
        if (surf::live()) { fields(); stand_off(); return; }
        gl.CreateBuffers(1,&unpack);
        constexpr GLenum flags=2|64|128; // write, persistent, coherent
        gl.NamedBufferStorage(unpack,3*slotBytes,nullptr,flags);
        void* mapped=gl.MapNamedBufferRange(unpack,0,3*slotBytes,flags);
        if (!mapped) { close(); return; }
        fields();
        start(std::move(grid),mapped);
        stand_off();
        frame(0,initialSea,false,blend);
    }
    void update(const View& v,FrameBlock& b) {
        if (surf::live()) {
            const float eye[3]={b.cam[0]/434,(b.cam[1]+2560)/434,b.cam[2]/434};
            float d[2]={v.rows[8],v.rows[10]}; const float n=std::hypot(d[0],d[1]); if (n>.01f) { d[0]/=n; d[1]/=n; }
            const float across=(b.cam[0]-347*1024)*v.rows[8]+(b.cam[2]-52*1024)*v.rows[10];
            const bool seen=!st.only && !v.under && b.cam[0]>240*1024 && b.cam[0]<480*1024 && b.cam[2]> -90*1024 && b.cam[2]<210*1024 && across+30*1024*std::abs(v.rows[8])+53*1024*std::abs(v.rows[10])> -2400;
            surf::step(v.seconds,{beach::tide(v.hour),v.swell,-v.wind*v.from[1],v.wind,{v.from[0],v.from[1]},seaglow::now()},seen,eye,d,tex[0],tex[1]);
            ready=true; blend=0;
            if (seen || b.coast[0][2]>1.5f) b.coast[0][2]=3;
            return;
        }
        if (!unpack) return;
        using namespace swash;
        for (int i=0;i<3;i++) if (fence[i]) {
            GLenum result=gl.ClientWaitSync(fence[i],0,0);
            if (result==0x911A || result==0x911C) {
                gl.DeleteSync(fence[i]); fence[i]=nullptr; release(i);
            }
        }
        float x=b.cam[0],z=b.cam[2];
        float across=(x-347*1024)*v.rows[8]+(z-52*1024)*v.rows[10];
        bool visible=!st.only && !v.under && x>260*1024 && x<445*1024 && z>-65*1024 && z<185*1024 &&
            across+19*1024*std::abs(v.rows[8])+53*1024*std::abs(v.rows[10])> -2400;
        int slot=frame(v.seconds,{beach::tide(v.hour),v.swell,-v.wind*v.from[1]},visible,blend);
        if (slot>=0) {
            layer=1-layer;
            gl.UseProgram(st.p_swash);
            gl.BindBufferBase(SSBO,14,unpack);
            gl.BindImageTexture(4,tex[0],0,1,0,0x88B9,0x805B);
            gl.BindImageTexture(5,tex[1],0,1,0,0x88B9,0x8058);
            gl.ProgramUniform2ui(st.p_swash,0,GLuint(slot*slotBytes/4),ready ? layer : 0);
            gl.DispatchCompute(width/16,rows/8,ready ? 1 : 2);
            gl.MemoryBarrier(0x08|0x20);
            gl.BindImageTexture(4,0,0,0,0,0x88B9,0x805B);
            gl.BindImageTexture(5,0,0,0,0,0x88B9,0x8058);
            gl.BindBufferBase(SSBO,14,0);
            fence[slot]=gl.FenceSync(0x9117,0);
            ready=true;
        }
        if (ready && (visible || b.coast[0][2]>1.5f)) b.coast[0][2]=3+blend;
    }
    void legs(FrameBlock& b) {
        if (!ready) return;
        float elapsed=std::clamp(b.cam[3]-st.shore_at[0][0],.001f,.1f);
        soak=std::max(0.f,soak-elapsed/19);
        for (int i=0;i<2 && b.body_at[3]>0;i++) {
            const float* toe=b.body[11+6*i];
            float x=b.cam[0]+toe[0],z=b.cam[2]+toe[2],y=b.cam[1]+toe[1];
            auto w=swash::at(x,z);
            if (!w.valid) continue;
            float* foot=b.coast[i+1];
            float* old=st.shore_at[i+1];
            foot[0]=x/434; foot[1]=z/434; foot[3]=0;
            if (seaglow::now()>.004f) {                      // a boot comes down: what lies in the wet sand flashes round it
                static bool down_[2]={true,true}; const float gap=y-(std::max)(w.surface,cityphys::ground(x,y+90,z)), pace=std::hypot(foot[0]-old[0],foot[1]-old[1])/elapsed;
                const bool down=gap<34 && pace<1.3f; if (down && !down_[i]) surf::touch(foot[0],foot[1],w.depth>.003f ? 1.25f : 1.f); down_[i]=down || (down_[i] && gap<60);
            }
            if (w.depth<.003f || y>w.surface+24) continue;
            float u=(foot[0]-old[0])/elapsed,d=(foot[1]-old[1])/elapsed;
            float speed=std::hypot(u,d);
            soak=std::max(soak,std::clamp((w.surface-y+25)/550.f,.06f,1.f));
            if (speed>.08f && speed<12) {
                foot[3]=std::min(1.f,speed*.43f);
                swash::push(x,z,u,d,foot[3]*elapsed*12);
            }
        }
        b.salt[0]=std::max(b.salt[0],soak);
    }
} bank;
}
void swash_mode(int on,float hour,float storm,float wind) {
    swashEnabled=on!=0; swashOnCard=on==1;
    initialSea={beach::tide(hour),storm,wind};
}
