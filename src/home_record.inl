// F10: a film of what the player sees (screen_film.h) and, at Home, the numbers and small pictures of the last twelve seconds
// from inside the game beside it, for finding faults. Local, only when asked for.
// One scaled GPU blit per present while armed. No readback until stopped.
namespace home_record {
constexpr int W=320, H=180, cols=18, capacity=720;
struct Stamp {
    unsigned long long ms, id;
    unsigned rooms;
    float eye[3], reach;
    bool camera, world, finish, sky;
    unsigned direction;
    float forward[3], lens[2], shelter;
    long long micros;
    int ax, ay, width, height;
    int player[3], room;
    int mode, weatherPass, applied, ready, home;
    int before, after, simulation;
    HDTrace hd;
    float snow, rain, depth, shaderSnow, shaderRain, roadWet, cloud, atmosphere, sun, hour, haze, inside;
    float fog[3];
};
struct Recorder {
    GLuint tex=0, fb=0;
    int n=0;
    bool armed=false;
    ULONGLONG start=0, notice=0;
    Stamp stamps[capacity]={};
} recorder;
const wchar_t* message=nullptr;
void show(const wchar_t* text, ULONGLONG until) {
    message=text;
    recorder.notice=until;
    if (text) wcscpy_s(g_hud.text,text);
    else g_hud.text[0]=0;
    g_hud.fresh=true;
}

bool save(Recorder& r) {
    static auto read=reinterpret_cast<void(RK_API*)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)>(
        GetProcAddress(GetModuleHandleW(L"opengl32.dll"),"glReadPixels"));
    if (!read || !r.n) return false;
    std::vector<unsigned char> rgba;
    try { rgba.resize(size_t(W)*H*4); } catch(const std::bad_alloc&) { return false; }
    const std::wstring root=std::wstring(module_dir())+L"\\trr_editor";
    CreateDirectoryW(root.c_str(),nullptr);
    const auto dir=root+L"\\captures";
    CreateDirectoryW(dir.c_str(),nullptr);
    const auto base=dir+L"\\home-"+std::to_wstring(r.start);
    FILE *raw=nullptr,*csv=nullptr;
    if (_wfopen_s(&raw,(base+L".raw").c_str(),L"wbx")) return false;
    if (_wfopen_s(&csv,(base+L".csv").c_str(),L"wbx")) { fclose(raw); return false; }
    fprintf(csv,"index,ms,frame,draws,x,y,z,reach,camera,world,finish,sky,move,fx,fy,fz,lensX,lensY,shelter,us,ax,ay,width,height,px,py,pz,room,weather,weatherPass,snow,rain,snowDepth,shaderSnow,shaderRain,roadWet,cloud,atmosphere,sun,hour,haze,inside,fogR,fogG,fogB,applied,weatherReady,weatherHome,hdBefore,hdAfter,hdSim,hdRender,hdSwap,hdInjected,terrain,hdDraw,lateRooms\n");
    GLint pack=0, layout[4]={};
    constexpr GLenum fields[]={0x0D02,0x0D03,0x0D04,0x0D05};
    g.GetIntegerv(0x88ED,&pack);
    if (pack) g.BindBuffer(0x88EB,0);
    for(int j=0;j<4;++j) {
        g.GetIntegerv(fields[j],&layout[j]);
        g.PixelStorei(fields[j],j==3?4:0);
    }
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_,r.fb);
    g.ReadBuffer(GL_COLOR_ATTACHMENT0_);
    bool ok=true;
    const int first=r.n>capacity?r.n-capacity:0;
    for(int j=first;j<r.n && ok;++j) {
        const int slot=j%capacity;
        const auto& s=r.stamps[slot];
        read(W*(slot%cols),H*(slot/cols),W,H,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        const uint32_t header[]={W,H};
        ok=fwrite(header,sizeof header,1,raw)==1 && fwrite(&s.ms,sizeof s.ms,1,raw)==1 &&
           fwrite(rgba.data(),rgba.size(),1,raw)==1 &&
           fprintf(csv,"%d,%llu,%llu,%u,%.1f,%.1f,%.1f,%.0f,%d,%d,%d,%d,%u,%.6f,%.6f,%.6f,%.7f,%.7f,%.4f,%lld,%d,%d,%d,%d,%d,%d,%d,%d"
                       ",%d,%d,%.5f,%.5f,%.3f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u\n",j-first,s.ms,s.id,s.rooms,
                   s.eye[0],s.eye[1],s.eye[2],s.reach,s.camera,s.world,s.finish,s.sky,
                   s.direction,s.forward[0],s.forward[1],s.forward[2],s.lens[0],s.lens[1],s.shelter,s.micros,
                   s.ax,s.ay,s.width,s.height,s.player[0],s.player[1],s.player[2],s.room,
                   s.mode,s.weatherPass,s.snow,s.rain,s.depth,s.shaderSnow,s.shaderRain,s.roadWet,
                   s.cloud,s.atmosphere,s.sun,s.hour,s.haze,s.inside,s.fog[0],s.fog[1],s.fog[2],s.applied,s.ready,s.home,
                   s.before,s.after,s.simulation,s.hd.render,s.hd.swap,int(s.hd.injected),int(s.hd.terrain),
                   int(s.hd.submitted),s.hd.late)>0;
    }
    for(int j=0;j<4;++j) g.PixelStorei(fields[j],layout[j]);
    if (pack) g.BindBuffer(0x88EB,GLuint(pack));
    const int a=fclose(raw), b=fclose(csv);
    log("Home film: %d frames, %llu, saved=%d",r.n-first,r.start,ok && !a && !b);
    return ok && !a && !b;
}

void tick(HDC dc, unsigned rooms, bool held) {
    auto& r=recorder;
    const bool key=editor_record_requested().exchange(false);
    if (!key && !r.armed && !message) return;
    const auto now=GetTickCount64();
    if (message && !r.armed && now>=r.notice) show(nullptr,0);
    const bool home=g_level.ok && g_level.number==0 && (game_in_level() || editor_active());
    // The film goes by itself: in every level, and on when the small recorder has to stop.
    static std::wstring film_name;
    if (key) {
        if (film::running()) { film::stop(); }
        else if (!r.armed) {
            const std::wstring root=std::wstring(module_dir())+L"\\trr_editor";
            CreateDirectoryW(root.c_str(),nullptr);
            CreateDirectoryW((root+L"\\captures").c_str(),nullptr);
            SYSTEMTIME t;
            GetLocalTime(&t);
            wchar_t name[64];
            swprintf_s(name,L"%04d-%02d-%02d_%02d-%02d-%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
            film_name=root+L"\\captures\\"+name;
            film::start(WindowFromDC(dc),(film_name+L".mp4").c_str());
            log("film: %ls.mp4 (tick %llu)",name,now);
            if (!home) show(L"REC   F10 to save",now+3000);
        } else if (!home) show(L"F10   Saved",now+2500);
    }
    if (!r.armed && (!key || !home)) return;
    RECT rc={};
    if (!g_ssr_ok || !g.PixelStorei || !g.BindBuffer || !GetClientRect(WindowFromDC(dc),&rc)) return;
    if (rc.right<16 || rc.bottom<16) return;
    GLint rd=0,draw=0,rb=0,bound=0,unpack=0;
    g.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING_,&rd);
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_,&draw);
    g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
    g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
    const bool sc=g.IsEnabled(GL_SCISSOR_TEST_)!=0, srgb=g.IsEnabled(GL_FRAMEBUFFER_SRGB_)!=0;
    if (sc) g.Disable(GL_SCISSOR_TEST_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_,0);
    g.GetIntegerv(GL_READ_BUFFER_,&rb);
    g.ReadBuffer(GL_BACK_);
    const bool stop=r.armed && (key || !home || now-r.start>=60000);
    if (!r.armed) {
        if (!r.tex) g.GenTextures(1,&r.tex);
        if (!r.fb) g.GenFramebuffers(1,&r.fb);
        g.BindTexture(GL_TEXTURE_2D,r.tex);
        g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,W*cols,H*(capacity/cols),0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        g.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_,r.fb);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_,GL_COLOR_ATTACHMENT0_,GL_TEXTURE_2D,r.tex,0);
        r.armed=r.fb && r.tex && g.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_)==GL_FRAMEBUFFER_COMPLETE_;
        r.start=now;
        r.n=0;
        show(r.armed?L"REC   F10 to save":L"REC unavailable",now+3000);
    }
    if (stop) {
        const bool ok=save(r);
        r.armed=false;
        g.BindTexture(GL_TEXTURE_2D,r.tex);
        g.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        film::stop();
        show(ok?L"F10   Saved":L"F10   Save failed",GetTickCount64()+2500);
    } else if (r.armed && !held) {
        const int slot=r.n++%capacity;
        const auto id=frame_id();
        LARGE_INTEGER stamp,freq;
        QueryPerformanceCounter(&stamp);
        QueryPerformanceFrequency(&freq);
        r.stamps[slot]={now,id,rooms,{g_fx.view[3],g_fx.view[7],g_fx.view[11]},g_far_reach,
                        g_cam_frame==id,g_pp.world==id,g_pp.done==id,g_sky.frame==id,
                        raw_input_flags()&15u,{-g_fx.view[8],-g_fx.view[9],-g_fx.view[10]},
                        {g_cam_proj[0],g_cam_proj[5]},g_far_in,
                        static_cast<long long>(stamp.QuadPart*(1000000.0/freq.QuadPart)),
                        raw_input_axis(0),raw_input_axis(1),int(rc.right),int(rc.bottom),{},-1};
        // A steady forecast alone does not prove that the finish drew snow.
        // Read the linked program's actual uniforms only while recording.
        // Mark absent passes with -1 rather than reporting stale clear skies.
        auto& s=r.stamps[slot];
        s.mode=weather::mode();
        s.applied=weather::state().applied.load(std::memory_order_acquire);
        s.ready=g_weather_ready;
        s.home=g_weather_home;
        const auto& h=stable::home_hd();
        s.before=h.before.load(std::memory_order_relaxed);
        s.after=h.after.load(std::memory_order_relaxed);
        s.simulation=h.simulation.load(std::memory_order_relaxed);
        s.hd=g_hd_trace;
        s.snow=weather::snow();
        s.rain=weather::rain();
        s.depth=g_wsnow_depth.load();
        s.weatherPass=s.finish && !(g_cut & 32768) && g_pp.p_fix && g.GetUniformfv;
        const auto sample=[&](GLint loc, float (&v)[4]) {
            for (float& value:v) value=-1.f;
            if (s.weatherPass && loc>=0) g.GetUniformfv(g_pp.p_fix,loc,v);
        };
        float u[4];
        sample(g_pp.home.snow,u); s.shaderSnow=u[0];
        sample(g_pp.home.shower,u); s.shaderRain=u[0]; s.roadWet=u[1];
        sample(g_pp.fx_atm,u); s.atmosphere=u[0]; s.cloud=u[2];
        sample(g_pp.fx_sun,u); s.sun=u[3];
        sample(g_pp.home.time,u); s.hour=u[3];
        sample(g_pp.fx_haze,u); s.haze=u[0];
        sample(g_pp.fx_hazei,u); s.inside=u[0];
        sample(g_pp.fx_hazec,u);
        for (int channel=0;channel<3;++channel) s.fog[channel]=u[channel];
        if (const auto* actor=tr1::lara_item()) {
            memcpy(r.stamps[slot].player,actor+tr1::ITEM_POS_X,sizeof r.stamps[slot].player);
            r.stamps[slot].room=*reinterpret_cast<const int16_t*>(actor+tr1::ITEM_ROOM);
        }
        const int x=W*(slot%cols),y=H*(slot/cols);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_,r.fb);
        g.BlitFramebuffer(0,0,rc.right,rc.bottom,x,y,x+W,y+H,0x4000,GL_LINEAR);
    }
    g.BindTexture(GL_TEXTURE_2D,GLuint(bound));
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(unpack));
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_,0);
    g.ReadBuffer(GLenum(rb));
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_,GLuint(rd));
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_,GLuint(draw));
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    if (sc) g.Enable(GL_SCISSOR_TEST_);
}
} // namespace home_record
