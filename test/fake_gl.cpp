// An opengl32.dll that draws nothing, for tests of the real render code without a card (shortage_rig.cpp): every call
// is taken, names are handed out and counted, so that what is made and not given back shows.
//   cl /LD /O2 /MT test\fake_gl.cpp /Fe:build\short\opengl32.dll
#define WIN32_LEAN_AND_MEAN
#define NOGDI                                              // (it declares the wgl functions that are made here)
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#define SHOWN extern "C" __declspec(dllexport)

enum { Textures, Buffers, Programs, Shaders, Arrays, Frames, Queries, Kinds };
static std::atomic<long> alive[Kinds];
static std::atomic<unsigned> next_name{1};
SHOWN long fake_alive(int kind) { return kind >= 0 && kind < Kinds ? alive[kind].load() : 0; }

static int64_t __stdcall nothing() { return 0; }
template <int K> static void __stdcall gen(int n, unsigned* out) { for (int i = 0; i < n; ++i) out[i] = next_name++; alive[K] += n; }
template <int K> static void __stdcall gen_of(unsigned, int n, unsigned* out) { gen<K>(n, out); }          // of a kind: glCreateTextures, glCreateQueries
template <int K> static void __stdcall del(int n, const unsigned* p) { for (int i = 0; i < n; ++i) if (p[i]) --alive[K]; }
// Which kinds of parts a program has: linked with a corner's and no surface's (or the other way) it draws nothing, and says it is good.
static std::atomic<unsigned char> kind_of[1 << 20], has[1 << 20];
static std::atomic<long> halves{0};
SHOWN long fake_halves() { return halves; }
static unsigned char bit_of(unsigned kind) { return kind == 0x8B31 ? 1 : kind == 0x8B30 ? 2 : kind == 0x91B9 ? 4 : 8; }
static void __stdcall attach(unsigned q, unsigned s) { has[q & 0xFFFFF] |= kind_of[s & 0xFFFFF]; }
static void __stdcall link(unsigned q) { const unsigned char h = has[q & 0xFFFFF]; if (h == 0 || (h & 3) == 1 || (h & 3) == 2) ++halves; }
static unsigned __stdcall create_program() { ++alive[Programs]; return next_name++; }
static unsigned __stdcall create_shader(unsigned kind) { ++alive[Shaders]; const unsigned n = next_name++; kind_of[n & 0xFFFFF] = bit_of(kind); return n; }
static void __stdcall delete_program(unsigned p) { if (p) --alive[Programs]; }
static void __stdcall delete_shader(unsigned p) { if (p) --alive[Shaders]; }
static void __stdcall status(unsigned, unsigned what, int* out) { *out = what == 0x8B84 ? 0 : 1; }          // done, and no log
static int __stdcall location(unsigned, const char*) { return 3; }
static unsigned __stdcall whole(unsigned) { return 0x8CD5; }
static void __stdcall query(unsigned, unsigned, void* out) { *static_cast<int*>(out) = 1; }
static void __stdcall query64(unsigned, unsigned, uint64_t* out) { *out = 1; }
static void __stdcall binary(unsigned, int, int* n, unsigned* f, void*) { if (n) *n = 0; if (f) *f = 0; }
static void __stdcall source(unsigned, int n, int* got, char* out) { if (got) *got = 0; if (out && n > 0) *out = 0; }
static void __stdcall attached(unsigned, int, int* n, unsigned*) { if (n) *n = 0; }
static void __stdcall active(unsigned, unsigned, int n, int* got, int* size, unsigned* type, char* name) { if (got) *got = 0; if (size) *size = 0; if (type) *type = 0; if (name && n > 0) *name = 0; }
static void __stdcall log_of(unsigned, int n, int* got, char* out) { if (got) *got = 0; if (out && n > 0) *out = 0; }
static void __stdcall uniform(unsigned, int, void* out) { memset(out, 0, 4); }
static void __stdcall read_back(unsigned, intptr_t, intptr_t n, void* out) { if (out && n > 0) memset(out, 0, size_t(n)); }
static void __stdcall four(unsigned, unsigned, void* out) { memset(out, 0, 16); }
static void __stdcall level(unsigned, int, unsigned, int* out) { *out = 0; }
static void __stdcall attachment(unsigned, unsigned, unsigned, int* out) { *out = 0; }

SHOWN void __stdcall glGetIntegerv(unsigned what, int* out) {
    switch (what) {
        case 0x0BA2: out[0] = out[1] = 0; out[2] = 1920; out[3] = 1080; break;       // the viewport
        case 0x0C10: out[0] = out[1] = 0; out[2] = 1920; out[3] = 1080; break;       // the scissors
        case 0x821B: *out = 4; break;                                                 // 4.6
        case 0x821C: *out = 6; break;
        case 0x0D33: *out = 16384; break;
        case 0x8073: case 0x88FF: *out = 2048; break;
        case 0x8E7E: case 0x8E7D: case 0x8E87: *out = 64; break;
        case 0x8DE1: *out = 1024; break;
        case 0x8DE0: *out = 256; break;
        case 0x90D6: case 0x90DA: case 0x90DC: case 0x90DD: *out = 16; break;          // blocks of storage a stage and all may have
        default: *out = 0;
    }
    if (*out == 0 && what == 0x8E7E) *out = 64;
}
SHOWN const uint8_t* __stdcall glGetString(unsigned what) {
    return reinterpret_cast<const uint8_t*>(what == 0x1F00 ? "NVIDIA Corporation" : what == 0x1F01 ? "NVIDIA GeForce RTX 3080 (nobody)" : what == 0x1F02 ? "4.6.0 nobody" : "4.60");
}
static const uint8_t* __stdcall stringi(unsigned, unsigned) { return reinterpret_cast<const uint8_t*>(""); }
SHOWN uint8_t __stdcall glIsEnabled(unsigned) { return 0; }
SHOWN void __stdcall glGetFloatv(unsigned, float* out) { *out = 0; }
SHOWN void __stdcall glGetBooleanv(unsigned, uint8_t* out) { *out = 0; }
SHOWN void __stdcall glGenTextures(int n, unsigned* out) { gen<Textures>(n, out); }
SHOWN void __stdcall glDeleteTextures(int n, const unsigned* p) { del<Textures>(n, p); }
SHOWN unsigned __stdcall glGetError() { return 0; }
SHOWN void __stdcall glReadPixels(int, int, int w, int h, unsigned format, unsigned type, void* out) {
    if (out && w > 0 && h > 0) memset(out, 0, size_t(w) * h * (type == 0x1401 ? format == 0x1903 || format == 0x1902 ? 1 : format == 0x1907 || format == 0x80E0 ? 3 : 4 : 4));
}
SHOWN void __stdcall glGetTexLevelParameteriv(unsigned t, int l, unsigned w, int* out) { level(t, l, w, out); }
#define PLAIN(name) SHOWN int64_t __stdcall name() { return 0; }
PLAIN(glEnable) PLAIN(glDisable) PLAIN(glBlendFunc) PLAIN(glDepthMask) PLAIN(glDepthFunc) PLAIN(glBindTexture)
PLAIN(glTexParameteri) PLAIN(glPixelStorei) PLAIN(glTexImage2D) PLAIN(glTexSubImage2D) PLAIN(glReadBuffer) PLAIN(glDrawBuffer)
PLAIN(glFinish) PLAIN(glViewport) PLAIN(glScissor) PLAIN(glClear) PLAIN(glClearColor) PLAIN(glDrawElements) PLAIN(glDrawArrays)
PLAIN(glColorMask) PLAIN(glCullFace) PLAIN(glFrontFace) PLAIN(glStencilFunc) PLAIN(glStencilOp) PLAIN(glStencilMask) PLAIN(glPolygonOffset) PLAIN(glHint)
PLAIN(glTexParameterfv) PLAIN(glTexParameterf) PLAIN(glCopyTexSubImage2D) PLAIN(glClearDepth) PLAIN(glClearStencil) PLAIN(glGetTexImage) PLAIN(glFlush) PLAIN(glLineWidth)

static const struct { const char* name; void* f; } named[] = {
#define F(n, f) {#n, reinterpret_cast<void*>(f)}
    F(glGenBuffers, &gen<Buffers>), F(glDeleteBuffers, &del<Buffers>), F(glGenVertexArrays, &gen<Arrays>), F(glDeleteVertexArrays, &del<Arrays>),
    F(glGenFramebuffers, &gen<Frames>), F(glDeleteFramebuffers, &del<Frames>), F(glGenQueries, &gen<Queries>), F(glDeleteQueries, &del<Queries>),
    F(glCreateBuffers, &gen<Buffers>), F(glCreateVertexArrays, &gen<Arrays>), F(glCreateFramebuffers, &gen<Frames>),
    F(glCreateTextures, &gen_of<Textures>), F(glCreateQueries, &gen_of<Queries>),
    F(glAttachShader, &attach), F(glLinkProgram, &link), F(glCreateProgram, &create_program), F(glCreateShader, &create_shader), F(glDeleteProgram, &delete_program), F(glDeleteShader, &delete_shader),
    F(glGetShaderiv, &status), F(glGetProgramiv, &status), F(glGetUniformLocation, &location), F(glGetAttribLocation, &location),
    F(glCheckFramebufferStatus, &whole), F(glGetQueryObjectiv, &query), F(glGetQueryObjectuiv, &query), F(glGetQueryObjectui64v, &query64),
    F(glGetProgramBinary, &binary), F(glGetShaderSource, &source), F(glGetAttachedShaders, &attached), F(glGetActiveUniform, &active), F(glGetActiveAttrib, &active),
    F(glGetShaderInfoLog, &log_of), F(glGetProgramInfoLog, &log_of), F(glGetUniformfv, &uniform), F(glGetUniformiv, &uniform), F(glGetUniformuiv, &uniform),
    F(glGetBufferSubData, &read_back), F(glGetSamplerParameteriv, &four), F(glGetSamplerParameterfv, &four), F(glGetStringi, &stringi),
    F(glGetFramebufferAttachmentParameteriv, &attachment)};
static std::atomic<bool> unknown_map{false};
SHOWN void* __stdcall wglGetProcAddress(const char* name) {
    for (const auto& n : named) if (!strcmp(n.name, name)) return n.f;
    if (strstr(name, "Map")) unknown_map = true;          // whoever wants a pointer back must be looked at
    if (GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name)) return nullptr;        // as the real one: 1.1 is asked of the DLL itself
    return strncmp(name, "wgl", 3) ? reinterpret_cast<void*>(&nothing) : nullptr;
}
SHOWN int fake_wants_map() { return unknown_map; }
PLAIN(wglMakeCurrent) PLAIN(wglDeleteContext) PLAIN(wglCreateContext)
