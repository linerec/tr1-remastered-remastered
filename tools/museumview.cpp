// The gallery without the game: museumview OUT_DIR WIDTH HEIGHT VIEWS.txt [PAINTINGS]
// VIEWS: name EX EY EZ TX TY TZ FOV [key=value ...], x and z in blocks, y in metres over the floor. Keys: show=first|peru|all|LETTERS
// (one a region: s sheet, e empty, n next, f filled), t=seconds, step=seconds of life before the picture, her=x,z, used=ID:seconds,
// away=ID:seconds nobody looked, visits, hour, ko, table, thing=ID (turns to that thing: E and T are then in metres in its own space).
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gl/gl.h>
#include "../src/museum.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"opengl32.lib")
#pragma comment(lib,"user32.lib")
#define RK_API __stdcall
using GLchar=char;
constexpr int GL_VERTEX_SHADER=0x8B31, GL_FRAGMENT_SHADER=0x8B30, GL_LINK_STATUS=0x8B82;
using namespace trmod;
using namespace kit;
namespace trmod {bool cfg_testing(){return true;}}
static void* load(const char* n) {
    void* p = (void*)wglGetProcAddress(n);
    if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1)
        p = (void*)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
    return p;
}
template <class F> static F get(const char* n) { return reinterpret_cast<F>(load(n)); }
template <class F> static bool load(F& f, const char* n) { f = get<F>(n); return f != nullptr; }
struct GL {
    void(RK_API* ActiveTexture)(GLenum) = nullptr;
    void(RK_API* AttachShader)(GLuint, GLuint) = nullptr;
    void(RK_API* BindBuffer)(GLenum, GLuint) = nullptr;
    void(RK_API* BindTexture)(GLenum, GLuint) = nullptr;
    void(RK_API* BindVertexArray)(GLuint) = nullptr;
    void(RK_API* BufferData)(GLenum, ptrdiff_t, const void*, GLenum) = nullptr;
    void(RK_API* CompileShader)(GLuint) = nullptr;
    GLuint(RK_API* CreateProgram)() = nullptr;
    GLuint(RK_API* CreateShader)(GLenum) = nullptr;
    void(RK_API* DeleteProgram)(GLuint) = nullptr;
    void(RK_API* DeleteShader)(GLuint) = nullptr;
    void(RK_API* DrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei) = nullptr;
    void(RK_API* EnableVertexAttribArray)(GLuint) = nullptr;
    void(RK_API* GenBuffers)(GLsizei, GLuint*) = nullptr;
    void(RK_API* GenTextures)(GLsizei, GLuint*) = nullptr;
    void(RK_API* GenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void(RK_API* GenerateMipmap)(GLenum) = nullptr;
    void(RK_API* GetIntegerv)(GLenum, GLint*) = nullptr;
    void(RK_API* GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void(RK_API* GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    GLint(RK_API* GetUniformLocation)(GLuint, const GLchar*) = nullptr;
    unsigned char(RK_API* IsEnabled)(GLenum) = nullptr;
    void(RK_API* LinkProgram)(GLuint) = nullptr;
    void(RK_API* ProgramUniform1iv)(GLuint, GLint, GLsizei, const GLint*) = nullptr;
    void(RK_API* ProgramUniform4fv)(GLuint, GLint, GLsizei, const GLfloat*) = nullptr;
    void(RK_API* ProgramUniformMatrix4fv)(GLuint, GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;
    void(RK_API* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void(RK_API* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* TexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void(RK_API* TexImage3D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* TexSubImage3D)(GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* UseProgram)(GLuint) = nullptr;
    void(RK_API* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
} g;
void setup(){
    g.ActiveTexture=get<decltype(g.ActiveTexture)>("glActiveTexture");
    g.AttachShader=get<decltype(g.AttachShader)>("glAttachShader");
    g.BindBuffer=get<decltype(g.BindBuffer)>("glBindBuffer");
    g.BindTexture=get<decltype(g.BindTexture)>("glBindTexture");
    g.BindVertexArray=get<decltype(g.BindVertexArray)>("glBindVertexArray");
    g.BufferData=get<decltype(g.BufferData)>("glBufferData");
    g.CompileShader=get<decltype(g.CompileShader)>("glCompileShader");
    g.CreateProgram=get<decltype(g.CreateProgram)>("glCreateProgram");
    g.CreateShader=get<decltype(g.CreateShader)>("glCreateShader");
    g.DeleteProgram=get<decltype(g.DeleteProgram)>("glDeleteProgram");
    g.DeleteShader=get<decltype(g.DeleteShader)>("glDeleteShader");
    g.DrawArraysInstanced=get<decltype(g.DrawArraysInstanced)>("glDrawArraysInstanced");
    g.EnableVertexAttribArray=get<decltype(g.EnableVertexAttribArray)>("glEnableVertexAttribArray");
    g.GenBuffers=get<decltype(g.GenBuffers)>("glGenBuffers");
    g.GenTextures=get<decltype(g.GenTextures)>("glGenTextures");
    g.GenVertexArrays=get<decltype(g.GenVertexArrays)>("glGenVertexArrays");
    g.GenerateMipmap=get<decltype(g.GenerateMipmap)>("glGenerateMipmap");
    g.GetIntegerv=get<decltype(g.GetIntegerv)>("glGetIntegerv");
    g.GetProgramiv=get<decltype(g.GetProgramiv)>("glGetProgramiv");
    g.GetShaderInfoLog=get<decltype(g.GetShaderInfoLog)>("glGetShaderInfoLog");
    g.GetShaderiv=get<decltype(g.GetShaderiv)>("glGetShaderiv");
    g.GetUniformLocation=get<decltype(g.GetUniformLocation)>("glGetUniformLocation");
    g.LinkProgram=get<decltype(g.LinkProgram)>("glLinkProgram");
    g.IsEnabled=get<decltype(g.IsEnabled)>("glIsEnabled");
    g.ProgramUniform1iv=get<decltype(g.ProgramUniform1iv)>("glProgramUniform1iv");
    g.ProgramUniform4fv=get<decltype(g.ProgramUniform4fv)>("glProgramUniform4fv");
    g.ProgramUniformMatrix4fv=get<decltype(g.ProgramUniformMatrix4fv)>("glProgramUniformMatrix4fv");
    g.ShaderSource=get<decltype(g.ShaderSource)>("glShaderSource");
    g.TexImage2D=get<decltype(g.TexImage2D)>("glTexImage2D");
    g.TexImage3D=get<decltype(g.TexImage3D)>("glTexImage3D");
    g.TexSubImage3D=get<decltype(g.TexSubImage3D)>("glTexSubImage3D");
    g.TexParameteri=get<decltype(g.TexParameteri)>("glTexParameteri");
    g.UseProgram=get<decltype(g.UseProgram)>("glUseProgram");
    g.VertexAttribPointer=get<decltype(g.VertexAttribPointer)>("glVertexAttribPointer");
}
GLuint compile(GLenum type,const std::string& code,const char*,GLuint){
    GLuint v=g.CreateShader(type);
    auto c=code.c_str();g.ShaderSource(v,1,&c,nullptr);g.CompileShader(v);
    int ok=0;g.GetShaderiv(v,0x8b81,&ok);
    if(!ok){char b[5000]={};g.GetShaderInfoLog(v,5000,nullptr,b);puts(b);return 0;}return v;
}
#include "../src/museum_gl.inl"
#include "../src/museum_scene.inl"
#include "museumview_stub.inl"
int wmain(int argc,wchar_t** a){
if(argc==2){                                        // --spots: where everything stands, in blocks
        static const char* names[]={"peru","greece","egypt","island","wall","venice","rig","tibet","china","india","pacific","london","desert","ice"};
        for(int k=0;k<museum::Regions;++k){const auto s=museum::region_spot(k);printf("%s %.3f %.3f %c\n",names[k],s.x/1024,s.z/1024,"EWSN"[s.side]);}
        for(int k=0;k<museum::kThings;++k){const auto s=museum::thing_spot(k);printf("%s %.3f %.3f %s\n",museum::thing(k).id,s.x/1024,s.z/1024,s.side==museum::North?"N":"counter");}
        return 0;
    }
    if(argc<5)return 1;
    const int W=_wtoi(a[2]), H=_wtoi(a[3]);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"machineview";
    wc.style = CS_OWNDC;
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"machineview", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {
        sizeof pf, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    HGLRC old = wglCreateContext(dc);
    wglMakeCurrent(dc, old);
    using Create = HGLRC(__stdcall*)(HDC, HGLRC, const int*);
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    if (auto c = reinterpret_cast<Create>(wglGetProcAddress("wglCreateContextAttribsARB")))
        if (HGLRC n = c(dc, old, want)) wglMakeCurrent(dc, n);
    auto gen = get<void(__stdcall*)(int, unsigned*)>("glGenFramebuffers");
    auto genr = get<void(__stdcall*)(int, unsigned*)>("glGenRenderbuffers");
    auto bindr = get<void(__stdcall*)(unsigned, unsigned)>("glBindRenderbuffer");
    auto stor = get<void(__stdcall*)(unsigned, unsigned, int, int)>("glRenderbufferStorage");
    auto att = get<void(__stdcall*)(unsigned, unsigned, unsigned, unsigned)>("glFramebufferRenderbuffer");
    auto bindf = get<void(__stdcall*)(unsigned, unsigned)>("glBindFramebuffer");
    auto clearc = get<void(__stdcall*)(float, float, float, float)>("glClearColor");
    auto clear = get<void(__stdcall*)(unsigned)>("glClear");
    auto view = get<void(__stdcall*)(int, int, int, int)>("glViewport");
    auto en = get<void(__stdcall*)(unsigned)>("glEnable");
    auto read = get<void(__stdcall*)(int, int, int, int, unsigned, unsigned, void*)>("glReadPixels");
    auto finish = get<void(__stdcall*)()>("glFinish");
    auto err = get<unsigned(__stdcall*)()>("glGetError");
    unsigned fb, rb[2];
    gen(1, &fb); genr(2, rb);
    // Twice the size: the game smooths its picture, here the halving does.
    const int S = 2, WW = W * S, HH = H * S;
    bindr(0x8D41, rb[0]); stor(0x8D41, 0x8C43, WW, HH); bindr(0x8D41, rb[1]); stor(0x8D41, 0x81A6, WW, HH);
    bindf(0x8D40, fb); att(0x8D40, 0x8CE0, 0x8D41, rb[0]); att(0x8D40, 0x8D00, 0x8D41, rb[1]);

    setup();
    using Blend = void(__stdcall*)(unsigned, unsigned);
    static auto blendf = get<Blend>("glBlendFunc");
    static auto enable = get<void(__stdcall*)(unsigned)>("glEnable");
    static auto disable = get<void(__stdcall*)(unsigned)>("glDisable");
    static auto mask = get<void(__stdcall*)(unsigned char)>("glDepthMask");
    const auto blend = [](int k) {
        if (k == 0) { disable(0x0BE2); mask(1); }
        if (k == 1) { enable(0x0BE2); mask(0); blendf(0x0306, 0x0300); }
        if (k == 2) { enable(0x0BE2); mask(0); blendf(0x0302, 0x0303); }
        if (k == 3) { disable(0x0BE2); mask(1); }
    };
    en(GL_DEPTH_TEST);
    en(0x8DB9);                                          // GL_FRAMEBUFFER_SRGB, as in the game
    glDepthFunc(GL_LEQUAL);
    g.ActiveTexture(0x84c7);
    MuseumScene scene;
    scene.pass.ask(true, argc > 5 ? a[5] : L"");
    if (!scene.pass.begin(false)) { puts("the programs do not compile"); return 3; }
    if (argc > 5 && !scene.pass.canvases) puts("no paintings there");
    for (int l = 0; l < 3; ++l) {
        int sum = 0, all = 0;
        for (auto& r : scene.pass.part[l]) sum += r.count / 3;
        printf("lod %d: furniture %d triangles;", l, sum);
        for (int t = 0; t < museum::kThings; ++t) { int n = 0; for (auto& r : scene.pass.things[l][t]) n += r.count / 3; all += n; printf(" %s %d", museum::thing(t).id, n); }
        printf("; things %d\n", all);
    }
    const char* wvs = R"GLSL(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 norm;
uniform vec4 rows[3];
uniform mat4 projection;
out vec3 w; flat out vec3 N;
void main(){ w=point;N=norm;vec3 e=point+norm*(abs(norm.y)>.5?-3.:-32.)-vec3(rows[0].w,rows[1].w,rows[2].w);
gl_Position=projection*vec4(dot(rows[0].xyz,e),dot(rows[1].xyz,e),dot(rows[2].xyz,e),1.);})GLSL";
    const char* wfs = R"GLSL(#version 330 core
in vec3 w; flat in vec3 N; out vec4 frag;
float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
float n2(vec2 p){vec2 i=floor(p),f=fract(p);f*=f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
void main(){
    vec3 c; float u=abs(N.x)>.5?w.z:w.x, y=w.y;
    if(N.y<-.5){ bool k=mod(floor(w.x/512.)+floor(w.z/512.),2.)<1.; float v=n2(w.xz*.012)*.5+n2(w.xz*.05)*.5; c=k?vec3(.62,.62,.52)*(.8+.3*v):vec3(.13,.13,.14)*(.7+.7*v); }
    else if(N.y>.5){ vec2 q=abs(fract(w.xz/1024.)-.5); float b=max(q.x,q.y); c=b>.45?vec3(.22,.10,.05):b>.40?vec3(.75,.47,.18):vec3(.55,.33,.12)*(.7+.6*n2(w.xz*.02)); }
    else if(y>-2304.){ float f=abs(fract(u/256.)-.5),g=abs(fract((y+1280.)/512.)-.5); bool r=f>.42||g>.45; c=(r?vec3(.42,.22,.09):vec3(.62,.34,.13))*(.75+.4*n2(vec2(u*.05,y*.006))); }
    else if(y>-3840.){ float d=n2(vec2(u,y)*.012)*.6+n2(vec2(u,y)*.03)*.4; c=mix(vec3(.12,.06,.12),vec3(.50,.20,.19),smoothstep(.47,.55,d)); }
    else c=vec3(.72,.66,.54);
    frag=vec4(pow(c,vec3(2.2)),1.);
})GLSL";
    const GLuint base = scene.pass.link(wvs, wfs, "room");
    if (!base) return 3;
    FILE* in = nullptr;
    if (_wfopen_s(&in, a[4], L"r")) return 2;
    char line[1024];
    std::vector<unsigned char> px(size_t(WW) * HH * 4), half(size_t(W) * H * 4);
    float clock = 100;
    while (fgets(line, sizeof line, in)) {
        std::istringstream s(line);
        std::string name, word, show = "first";
        float e[3], t[3], fov, step = 0;
        if (line[0] == '#' || !(s >> name >> e[0] >> e[1] >> e[2] >> t[0] >> t[1] >> t[2] >> fov)) continue;
        museum::State st;
        st.on = true;
        V3 her{43.3f * 1024, museum::kFloor - 700, 45.2f * 1024};
        int about = -1, away = -1, used = -1;
        float ago = 0, gone = 0;
        while (s >> word) {
            const auto q = word.find('=');
            const std::string k = word.substr(0, q), v = q == std::string::npos ? "" : word.substr(q + 1);
            const auto which = [&](const std::string& n) { for (int i = 0; i < museum::kThings; ++i) if (n == museum::thing(i).id) return i; return -1; };
            if (k == "show") show = v;
            if (k == "t") clock = float(atof(v.c_str()));
            if (k == "step") step = float(atof(v.c_str()));
            if (k == "her") { her.x = float(atof(v.c_str())) * 1024; her.z = float(atof(v.c_str() + v.find(',') + 1)) * 1024; }
            if (k == "ko") st.korean = true;
            if (k == "table") st.table = true;
            if (k == "ticket") st.ticket = true;
            if (k == "visits") st.visits = atoi(v.c_str());
            if (k == "hour") st.hour = float(atof(v.c_str()));
            if (k == "thing") about = which(v);
            if (k == "used") { used = which(v.substr(0, v.find(':'))); ago = float(atof(v.c_str() + v.find(':') + 1)); }
            if (k == "away") { away = which(v.substr(0, v.find(':'))); gone = float(atof(v.c_str() + v.find(':') + 1)); }
        }
        const std::string set = show == "first" ? "nsesssesesssse" : show == "peru" ? "fnesnsesesssse" : show == "all" ? "ffffffffffffff" : show;
        for (int k = 0; k < museum::Regions && k < int(set.size()); ++k)
            st.stand[k] = set[k] == 's' ? museum::Sheeted : set[k] == 'n' ? museum::Next : set[k] == 'f' ? museum::Filled : museum::Empty;
        V3 E{e[0] * 1024, museum::kFloor - e[1] * 434, e[2] * 1024}, T{t[0] * 1024, museum::kFloor - t[1] * 434, t[2] * 1024};
        if (about >= 0) {
            const auto at = museum::thing_spot(about);
            const Mat m = museum::frame({at.x, museum::kFloor - at.top, at.z}, at.side);
            E = m({e[0] * 434, e[1] * 434, e[2] * 434}); T = m({t[0] * 434, t[1] * 434, t[2] * 434});
        }
        const V3 f = unit(T - E), r = unit(cross(f, {0, -1, 0})), u = cross(r, f);
        const float rows[12] = {r.x, r.y, r.z, E.x, u.x, u.y, u.z, E.y, -f.x, -f.y, -f.z, E.z};
        const float z = 1 / std::tan(fov * kDeg * .5f);
        const float proj[16] = {z * H / W, 0, 0, 0, 0, z, 0, 0, 0, 0, -1.0004f, -1, 0, 0, -16.f, 0};
        if (!scene.pass.begin(st.korean)) return 3;
        if (about >= 0) her = {E.x, museum::kFloor - 700, E.z};
        if (about >= 0) for (int k = 0; k < museum::kThings; ++k) scene.warm[k] = k == about;
        if (away >= 0) scene.known[away].unseen = gone;
        if (used >= 0) { st.uses[used] = 1; st.used[used] = clock + step - ago; }
        for (float x = 0;; x += 1 / 30.f) {              // it lives a little before it is looked at
            const bool now = x >= step;
            st.time = clock + (now ? step : x);
            view(0, 0, WW, HH); clearc(.001f, .001f, .001f, 1); clear(0x4100);
            g.BindVertexArray(scene.pass.vao); g.UseProgram(base);
            g.ProgramUniform4fv(base, g.GetUniformLocation(base, "rows"), 3, rows);
            g.ProgramUniformMatrix4fv(base, g.GetUniformLocation(base, "projection"), 1, 0, proj);
            g.DrawArraysInstanced(GL_TRIANGLES, scene.pass.sides.first, scene.pass.sides.count, 1);
            g.UseProgram(scene.pass.program);
            scene.pass.frame();
            const V3 hip = her + V3{0, 270, 0}, floor{her.x, museum::kFloor, her.z};
            scene.pass.body(her + V3{0, 60, 0}, hip, 74); scene.pass.body(her, her + V3{0, -20, 0}, 46);
            scene.pass.body(hip, floor + V3{-45, 0, 0}, 36); scene.pass.body(hip, floor + V3{45, 0, 0}, 36);
            scene.pass.body(her + V3{-85, 90, 0}, her + V3{-120, 330, 0}, 24); scene.pass.body(her + V3{85, 90, 0}, her + V3{120, 330, 0}, 24);
            museum::Ear ear{nullptr, [](void*, const char* n, float gain, float) { printf("  sound %s %.2f\n", n, gain); }};
            g.BindVertexArray(0);                        // as in the game: between two frames others have been at the card
            g.UseProgram(0); g.BindTexture(0x8C1A, 0);
            if (!scene.pass.begin(false)) return 3;
            scene.draw(st, rows, proj, her, ear, blend);
            if (now) break;
        }
        clock = st.time;
        finish();
        read(0, 0, WW, HH, 0x80E1, 0x1401, px.data());
        for (int j = 0; j < H; ++j) for (int i = 0; i < W; ++i) for (int c = 0; c < 4; ++c) {
            int sum = 0;
            for (int b = 0; b < S; ++b) for (int d = 0; d < S; ++d) sum += px[(size_t(j * S + b) * WW + i * S + d) * 4 + c];
            half[(size_t(j) * W + i) * 4 + c] = uint8_t(sum / (S * S));
        }
        wchar_t path[500];
        swprintf_s(path, L"%ls\\%hs.bmp", a[1], name.c_str());
        FILE* o = nullptr;
        if (!_wfopen_s(&o, path, L"wb") && o) {
            BITMAPFILEHEADER bf = {0x4D42, DWORD(54 + half.size()), 0, 0, 54};
            BITMAPINFOHEADER bi = {40, W, H, 1, 32, 0, DWORD(half.size())};
            fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(half.data(), 1, half.size(), o); fclose(o);
        }
        if (auto x = err()) { printf("GL error %x\n", x); return 4; }
        printf("%s\n", name.c_str());
    }
    fclose(in);
    return 0;
}
