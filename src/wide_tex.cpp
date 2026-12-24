// More HD pictures in one level: the engine change described in wide_tex.h.
#include "common.h"
#include "wide_tex.h"
#include "mem_note.h"
#include "trg_size.h"

#include <string>
#include <vector>

namespace trmod {
namespace wide {
bool g_beside = false;
namespace {

// Memory within +-2 GB of `target` (a rip-relative lea there can reach it), as proxy.cpp's alloc_near.
void* alloc_near(void* target, size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity;
    const uintptr_t t = reinterpret_cast<uintptr_t>(target);
    for (uintptr_t d = gran; d < 0x70000000u; d += gran)
        for (int dir = 0; dir < 2; ++dir) {
            const uintptr_t a = (dir ? t + d : (t > d ? t - d : 0)) & ~(gran - 1);
            if (!a) continue;
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(a), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))
                return p;
        }
    return nullptr;
}

using GLuint = unsigned;
using GLint = int;
using GLenum = unsigned;
using GLsizei = int;
using GLboolean = unsigned char;
constexpr GLenum GL_MAX_ARRAY_TEXTURE_LAYERS = 0x88FF, GL_VERTEX_SHADER = 0x8B31, GL_SHADER_TYPE = 0x8B4F,
                 GL_COMPILE_STATUS = 0x8B81, GL_LINK_STATUS = 0x8B82, GL_INFO_LOG_LENGTH = 0x8B84,
                 GL_ACTIVE_UNIFORMS = 0x8B86, GL_SHADER_SOURCE_LENGTH = 0x8B88, GL_ACTIVE_ATTRIBUTES = 0x8B89;

struct Gl {
    void(WINAPI* GetIntegerv)(GLenum, GLint*);
    GLenum(WINAPI* GetError)();
    void(WINAPI* DeleteTextures)(GLsizei, const GLuint*);
    GLboolean(WINAPI* IsProgram)(GLuint);
    void(WINAPI* GetAttachedShaders)(GLuint, GLsizei, GLsizei*, GLuint*);
    void(WINAPI* GetShaderiv)(GLuint, GLenum, GLint*);
    void(WINAPI* GetShaderSource)(GLuint, GLsizei, GLsizei*, char*);
    GLuint(WINAPI* CreateShader)(GLenum);
    void(WINAPI* ShaderSource)(GLuint, GLsizei, const char* const*, const GLint*);
    void(WINAPI* CompileShader)(GLuint);
    void(WINAPI* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, char*);
    void(WINAPI* DeleteShader)(GLuint);
    void(WINAPI* AttachShader)(GLuint, GLuint);
    void(WINAPI* DetachShader)(GLuint, GLuint);
    void(WINAPI* LinkProgram)(GLuint);
    void(WINAPI* GetProgramiv)(GLuint, GLenum, GLint*);
    void(WINAPI* GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, char*);
    void(WINAPI* GetActiveUniform)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, char*);
    void(WINAPI* GetActiveAttrib)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, char*);
    GLint(WINAPI* GetUniformLocation)(GLuint, const char*);
    GLint(WINAPI* GetAttribLocation)(GLuint, const char*);
    GLint(WINAPI* GetFragDataLocation)(GLuint, const char*);
    void(WINAPI* GetUniformfv)(GLuint, GLint, float*);
    void(WINAPI* GetUniformiv)(GLuint, GLint, GLint*);
    void(WINAPI* GetUniformuiv)(GLuint, GLint, GLuint*);
    void(WINAPI* Pf[4])(GLuint, GLint, GLsizei, const float*);          // glProgramUniform{1-4}fv
    void(WINAPI* Pi[4])(GLuint, GLint, GLsizei, const GLint*);          // glProgramUniform{1-4}iv
    void(WINAPI* Pu[4])(GLuint, GLint, GLsizei, const GLuint*);         // glProgramUniform{1-4}uiv
    void(WINAPI* Pm[3])(GLuint, GLint, GLsizei, GLboolean, const float*);   // glProgramUniformMatrix{2-4}fv
} gl;
bool g_gl_basic = false, g_gl_link = false;

void* gl_proc(const char* name) {
    static HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    using WglGet = PROC(WINAPI*)(LPCSTR);
    static WglGet wgl = ogl ? reinterpret_cast<WglGet>(GetProcAddress(ogl, "wglGetProcAddress")) : nullptr;
    void* p = wgl ? reinterpret_cast<void*>(wgl(name)) : nullptr;
    const uintptr_t v = reinterpret_cast<uintptr_t>(p);
    if (v == 0 || v == 1 || v == 2 || v == 3 || v == static_cast<uintptr_t>(-1))
        p = ogl ? reinterpret_cast<void*>(GetProcAddress(ogl, name)) : nullptr;
    return p;
}

template <typename T>
bool load(T& f, const char* name) {
    f = reinterpret_cast<T>(gl_proc(name));
    return f != nullptr;
}

// GL 1.1 for the texture array: any time on the GL thread
bool gl_basic() {
    if (g_gl_basic) return true;
    g_gl_basic = load(gl.GetIntegerv, "glGetIntegerv") && load(gl.GetError, "glGetError") &&
                 load(gl.DeleteTextures, "glDeleteTextures");
    return g_gl_basic;
}

// The rest, to link the room programs again (with a GL context current)
bool gl_link() {
    if (g_gl_link) return true;
    static const char* const k_pf[4] = {"glProgramUniform1fv", "glProgramUniform2fv", "glProgramUniform3fv",
                                        "glProgramUniform4fv"};
    static const char* const k_pi[4] = {"glProgramUniform1iv", "glProgramUniform2iv", "glProgramUniform3iv",
                                        "glProgramUniform4iv"};
    static const char* const k_pu[4] = {"glProgramUniform1uiv", "glProgramUniform2uiv", "glProgramUniform3uiv",
                                        "glProgramUniform4uiv"};
    static const char* const k_pm[3] = {"glProgramUniformMatrix2fv", "glProgramUniformMatrix3fv",
                                        "glProgramUniformMatrix4fv"};
    bool ok = gl_basic() && load(gl.IsProgram, "glIsProgram") &&
              load(gl.GetAttachedShaders, "glGetAttachedShaders") && load(gl.GetShaderiv, "glGetShaderiv") &&
              load(gl.GetShaderSource, "glGetShaderSource") && load(gl.CreateShader, "glCreateShader") &&
              load(gl.ShaderSource, "glShaderSource") && load(gl.CompileShader, "glCompileShader") &&
              load(gl.GetShaderInfoLog, "glGetShaderInfoLog") && load(gl.DeleteShader, "glDeleteShader") &&
              load(gl.AttachShader, "glAttachShader") && load(gl.DetachShader, "glDetachShader") &&
              load(gl.LinkProgram, "glLinkProgram") && load(gl.GetProgramiv, "glGetProgramiv") &&
              load(gl.GetProgramInfoLog, "glGetProgramInfoLog") && load(gl.GetActiveUniform, "glGetActiveUniform") &&
              load(gl.GetActiveAttrib, "glGetActiveAttrib") && load(gl.GetUniformLocation, "glGetUniformLocation") &&
              load(gl.GetAttribLocation, "glGetAttribLocation") &&
              load(gl.GetFragDataLocation, "glGetFragDataLocation") && load(gl.GetUniformfv, "glGetUniformfv") &&
              load(gl.GetUniformiv, "glGetUniformiv") && load(gl.GetUniformuiv, "glGetUniformuiv");
    for (int i = 0; ok && i < 4; ++i)
        ok = load(gl.Pf[i], k_pf[i]) && load(gl.Pi[i], k_pi[i]) && load(gl.Pu[i], k_pu[i]);
    for (int i = 0; ok && i < 3; ++i) ok = load(gl.Pm[i], k_pm[i]);
    g_gl_link = ok;
    return ok;
}

uint8_t* g_exe = nullptr;
uint16_t* g_list = nullptr;   // the level's id list (moved), or null when the change is off
bool g_on = false;

// ------------------------------------------------------------------------------------------- the texture array
using LoadListFn = void (*)(const char* path, uint16_t* ids, uint16_t count);
using LoadMoreFn = void (*)(const char* path, uint16_t* ids, uint16_t first, uint16_t count);
using CreateClassFn = void (*)(int cls);
LoadListFn g_load_list = nullptr;
LoadMoreFn g_load_more = nullptr;
int g_gl_max = 0;
int g_short_warned = -1;   // the count last warned about (once per count)

int32_t* class3() { return reinterpret_cast<int32_t*>(g_exe + X_CLASSES + CLASS * 0x1C); }

void make_class(int slices) {
    GLuint* names = reinterpret_cast<GLuint*>(g_exe + X_TEX_NAMES);
    gl.DeleteTextures(1, &names[CLASS]);
    names[CLASS] = 0;
    class3()[2] = slices;
    reinterpret_cast<CreateClassFn>(g_exe + X_CREATE_CLASS)(CLASS);
    int32_t* bound = reinterpret_cast<int32_t*>(g_exe + X_BOUND);   // the game binds them again at its next draw
    for (int i = 0; i < 4; ++i) bound[i] = -1;
}

// Class 3 with `slices` slices (empty: the caller loads the pictures again). Back to 384 if the GPU says no.
void remake(int slices) {
    const int old = class3()[2];
    for (int i = 0; i < 16 && gl.GetError() != 0; ++i) {}
    make_class(slices);
    const GLenum err = gl.GetError();
    if (err == 0) {
        log("wide: the HD picture array made again with %d slices (was %d; %.0f MB)", slices, old,
            slices * 349440.0 / 1e6);
        mem_note("the HD pictures' array");
        return;
    }
    log("wide: the GPU refused %d slices of 512 x 512 (GL error 0x%X); back to %d", slices, err, GAME_SLICES);
    if (slices != GAME_SLICES) make_class(GAME_SLICES);
}

// The pictures of a list of n that fit now (class 3 made again to fit them if it must: *remade).
int fit(int n, bool grow_only, bool* remade) {
    if (!g_gl_max) {
        GLint m = 0;
        gl.GetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &m);
        g_gl_max = m > GAME_SLICES ? m : GAME_SLICES;
        log("wide: the GPU takes texture arrays of up to %d slices", m);
    }
    const int have = class3()[2];
    const int want = slices_for(n, have, g_gl_max, grow_only, g_beside);
    *remade = want != have;
    if (*remade) remake(want);
    const int room = class3()[2] - 1;
    if (n > room && n != g_short_warned) {
        g_short_warned = n;
        log("wide: %d HD pictures in the level, room for %d: the rest are not loaded", n, room);
    }
    return n < room ? n : room;
}

void load_list_hook(const char* path, uint16_t* ids, uint16_t count) {
    if (ids != g_list || !gl_basic()) {
        g_load_list(path, ids, count);
        return;
    }
    bool remade = false;
    const int n = fit(count, false, &remade);
    if (count >= GAME_SLICES - 1 || remade) log("wide: the level's list: %d HD pictures, %d loaded", count, n);
    g_load_more(path, ids, 0, static_cast<uint16_t>(n));
}

void load_more_hook(const char* path, uint16_t* ids, uint16_t first, uint16_t count) {
    if (ids != g_list || !gl_basic()) {
        g_load_more(path, ids, first, count);
        return;
    }
    bool remade = false;
    const int n = fit(first + count, true, &remade);
    if (remade) {
        log("wide: %d more HD pictures (%d in all): every one loaded again", count, first + count);
        g_load_more(path, ids, 0, static_cast<uint16_t>(n));
    } else if (first < n) {
        g_load_more(path, ids, first, static_cast<uint16_t>(n - first));
    }
}

bool write_slot(void** slot, void* value) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    *slot = value;
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

bool write_code(uint8_t* at, const void* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}

// ------------------------------------------------------------------------------------ the room vertex shaders
using UseProgramFn = void(WINAPI*)(GLuint);
UseProgramFn g_next_use = nullptr;
bool g_relinked = false;

struct Uni {
    std::string name;
    GLint loc;
    char kind;   // f, i, u (n components), m (n x n)
    int n;
    float f[16];
    GLint i[4];
    GLuint u[4];
};

bool uniform_kind(GLenum t, char& kind, int& n) {
    struct K { GLenum t; char kind; int n; };
    static const K k[] = {
        {0x1406, 'f', 1}, {0x8B50, 'f', 2}, {0x8B51, 'f', 3}, {0x8B52, 'f', 4},   // float, vec2-4
        {0x1404, 'i', 1}, {0x8B53, 'i', 2}, {0x8B54, 'i', 3}, {0x8B55, 'i', 4},   // int, ivec2-4
        {0x8B56, 'i', 1}, {0x8B57, 'i', 2}, {0x8B58, 'i', 3}, {0x8B59, 'i', 4},   // bool, bvec2-4
        {0x1405, 'u', 1}, {0x8DC6, 'u', 2}, {0x8DC7, 'u', 3}, {0x8DC8, 'u', 4},   // uint, uvec2-4
        {0x8B5A, 'm', 2}, {0x8B5B, 'm', 3}, {0x8B5C, 'm', 4},                     // mat2-4
    };
    for (const K& e : k)
        if (e.t == t) {
            kind = e.kind;
            n = e.n;
            return true;
        }
    if ((t >= 0x8B5D && t <= 0x8B64) || (t >= 0x8DC0 && t <= 0x8DD8) || (t >= 0x9108 && t <= 0x910D)) {
        kind = 'i';   // a sampler: its texture unit
        n = 1;
        return true;
    }
    return false;
}

bool save_uniforms(GLuint p, std::vector<Uni>& out) {
    out.clear();
    GLint count = 0;
    gl.GetProgramiv(p, GL_ACTIVE_UNIFORMS, &count);
    for (GLint i = 0; i < count; ++i) {
        char name[256] = {};
        GLsizei len = 0;
        GLint size = 0;
        GLenum type = 0;
        gl.GetActiveUniform(p, static_cast<GLuint>(i), sizeof name, &len, &size, &type, name);
        if (strncmp(name, "gl_", 3) == 0) continue;
        Uni u{};
        if (!uniform_kind(type, u.kind, u.n)) {
            log("wide: program %u: uniform %s of type 0x%X not handled", p, name, type);
            return false;
        }
        std::string base = name;
        if (base.size() > 3 && base.compare(base.size() - 3, 3, "[0]") == 0) base.resize(base.size() - 3);
        for (GLint k = 0; k < size; ++k) {
            u.name = size > 1 ? base + "[" + std::to_string(k) + "]" : std::string(name);
            u.loc = gl.GetUniformLocation(p, u.name.c_str());
            if (u.loc < 0) continue;
            if (u.kind == 'f' || u.kind == 'm') gl.GetUniformfv(p, u.loc, u.f);
            else if (u.kind == 'i') gl.GetUniformiv(p, u.loc, u.i);
            else gl.GetUniformuiv(p, u.loc, u.u);
            out.push_back(u);
        }
    }
    return true;
}

void restore_uniforms(GLuint p, const std::vector<Uni>& us) {
    for (const Uni& u : us) {
        const GLint loc = gl.GetUniformLocation(p, u.name.c_str());
        if (loc < 0) continue;
        if (u.kind == 'f') gl.Pf[u.n - 1](p, loc, 1, u.f);
        else if (u.kind == 'm') gl.Pm[u.n - 2](p, loc, 1, 0, u.f);
        else if (u.kind == 'i') gl.Pi[u.n - 1](p, loc, 1, u.i);
        else gl.Pu[u.n - 1](p, loc, 1, u.u);
    }
}

struct Attr { std::string name; GLint loc; };

void save_attribs(GLuint p, std::vector<Attr>& out) {
    out.clear();
    GLint count = 0;
    gl.GetProgramiv(p, GL_ACTIVE_ATTRIBUTES, &count);
    for (GLint i = 0; i < count; ++i) {
        char name[256] = {};
        GLsizei len = 0;
        GLint size = 0;
        GLenum type = 0;
        gl.GetActiveAttrib(p, static_cast<GLuint>(i), sizeof name, &len, &size, &type, name);
        if (strncmp(name, "gl_", 3) == 0) continue;
        out.push_back({name, gl.GetAttribLocation(p, name)});
    }
}

std::string shader_text(GLuint sh) {
    GLint len = 0;
    gl.GetShaderiv(sh, GL_SHADER_SOURCE_LENGTH, &len);
    if (len <= 1) return std::string();
    std::string s(static_cast<size_t>(len), '\0');
    GLsizei got = 0;
    gl.GetShaderSource(sh, len, &got, &s[0]);
    s.resize(static_cast<size_t>(got));
    return s;
}

bool linked(GLuint p) {
    GLint ok = 0;
    gl.GetProgramiv(p, GL_LINK_STATUS, &ok);
    return ok != 0;
}

// 1: linked again with the decode, 0: not a room program, -1: failed (the program is as it was)
int relink(GLuint p) {
    GLuint sh[8] = {};
    GLsizei n = 0;
    gl.GetAttachedShaders(p, 8, &n, sh);
    GLuint vs = 0;
    for (GLsizei i = 0; i < n; ++i) {
        GLint type = 0;
        gl.GetShaderiv(sh[i], GL_SHADER_TYPE, &type);
        if (type == static_cast<GLint>(GL_VERTEX_SHADER)) vs = sh[i];
    }
    if (!vs) return 0;
    std::string src = shader_text(vs);
    if (!patch_vs(src) || !linked(p)) return 0;
    std::vector<Uni> us;
    std::vector<Attr> as;
    if (!save_uniforms(p, us)) return -1;
    save_attribs(p, as);
    const GLint frag = gl.GetFragDataLocation(p, "fragColor");
    const GLuint vs2 = gl.CreateShader(GL_VERTEX_SHADER);
    const char* text = src.c_str();
    gl.ShaderSource(vs2, 1, &text, nullptr);
    gl.CompileShader(vs2);
    GLint ok = 0;
    gl.GetShaderiv(vs2, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char msg[1024] = {};
        gl.GetShaderInfoLog(vs2, sizeof msg, nullptr, msg);
        log("wide: program %u: the vertex shader with the decode does not compile: %s", p, msg);
        gl.DeleteShader(vs2);
        return -1;
    }
    gl.DetachShader(p, vs);
    gl.AttachShader(p, vs2);
    gl.LinkProgram(p);
    const char* why = nullptr;
    if (!linked(p)) why = "does not link";
    for (size_t i = 0; !why && i < us.size(); ++i)
        if (gl.GetUniformLocation(p, us[i].name.c_str()) != us[i].loc) why = "moves its uniforms";
    for (size_t i = 0; !why && i < as.size(); ++i)
        if (gl.GetAttribLocation(p, as[i].name.c_str()) != as[i].loc) why = "moves its attributes";
    if (!why && gl.GetFragDataLocation(p, "fragColor") != frag) why = "moves its output";
    if (why) {
        char msg[1024] = {};
        gl.GetProgramInfoLog(p, sizeof msg, nullptr, msg);
        log("wide: program %u with the decode %s; kept as it was %s", p, why, msg);
        gl.DetachShader(p, vs2);
        gl.AttachShader(p, vs);
        gl.LinkProgram(p);
        restore_uniforms(p, us);
        gl.DeleteShader(vs2);
        if (!linked(p)) log("wide: program %u does not link again as it was!", p);
        return -1;
    }
    restore_uniforms(p, us);
    gl.DeleteShader(vs2);   // (goes with the program)
    return 1;
}

void relink_all() {
    if (!gl_link()) {
        log("wide: the GL functions to link programs again are missing; layers over 255 are not drawn right");
        return;
    }
    const ULONGLONG t0 = GetTickCount64();
    int done = 0, failed = 0, progs = 0;
    for (GLuint p = 1; p < 4096; ++p) {
        if (!gl.IsProgram(p)) continue;
        ++progs;
        const int r = relink(p);
        if (r > 0) ++done;
        else if (r < 0) ++failed;
    }
    log("wide: %d of %d game programs draw rooms; linked again with layers up to %d (%d failed, %llu ms)", done + failed,
        progs, MAX_LAYER, failed, GetTickCount64() - t0);
}

void** use_slot() { return reinterpret_cast<void**>(g_exe + X_GL_USEPROGRAM); }

void WINAPI use_program_hook(GLuint p) {
    if (!g_relinked) {
        g_relinked = true;
        relink_all();
        if (*use_slot() == reinterpret_cast<void*>(&use_program_hook)) write_slot(use_slot(), reinterpret_cast<void*>(g_next_use));
    }
    g_next_use(p);
}

}  // namespace

void delete_textures(int n, const uint32_t* names) {
    if (gl_basic()) gl.DeleteTextures(n, names);
}
uint16_t* list() { return g_list ? g_list : (g_base ? reinterpret_cast<uint16_t*>(g_base + RVA_LIST) : nullptr); }

bool setup() {
    if (!cfg_int(L"engine", L"wide_textures", 1)) {
        log("wide: off ([engine] wide_textures=0): 255 HD pictures a level at most");
        return false;
    }
    uint8_t* const exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(exe + reinterpret_cast<IMAGE_DOS_HEADER*>(exe)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != trg::EXE_TIMESTAMP || nt->OptionalHeader.SizeOfImage != trg::EXE_IMAGE_SIZE) {
        log("wide: the game's exe is not the supported build; 255 HD pictures a level at most");
        return false;
    }
    void** const iface = reinterpret_cast<void**>(exe + X_IFACE);
    void** const s_list = iface + IFACE_LOAD_LIST / sizeof(void*);
    void** const s_more = iface + IFACE_LOAD_MORE / sizeof(void*);
    static const int32_t k_class3[5] = {512, 512, GAME_SLICES, 6, 6};
    static const uint8_t k_trm_cap[5] = {0xB8, 0x80, 0x01, 0x00, 0x00};
    static const uint8_t k_create[10] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10};
    if (*s_list != exe + X_LOAD_LIST || *s_more != exe + X_LOAD_MORE ||
        memcmp(exe + X_CLASSES + CLASS * 0x1C, k_class3, sizeof k_class3) != 0 ||
        memcmp(exe + X_CREATE_CLASS, k_create, sizeof k_create) != 0 ||
        memcmp(g_base + RVA_TRM_CAP, k_trm_cap, sizeof k_trm_cap) != 0) {
        log("wide: the texture loaders are not as expected; 255 HD pictures a level at most");
        return false;
    }
    uint16_t* const moved = static_cast<uint16_t*>(alloc_near(g_base + RVA_LIST, LIST_CAP * sizeof(uint16_t)));
    if (!moved) {
        log("wide: no memory near the game for the list; 255 HD pictures a level at most");
        return false;
    }
    // every lea first (all or none), then the writes
    const uintptr_t old_list = reinterpret_cast<uintptr_t>(g_base + RVA_LIST);
    for (uint32_t rva : k_list_leas)
        if (lea_target(g_base + rva) != old_list) {
            log("wide: the list's lea at +0x%X differs; 255 HD pictures a level at most", rva);
            VirtualFree(moved, 0, MEM_RELEASE);
            return false;
        }
    memcpy(moved, g_base + RVA_LIST, GAME_LIST * sizeof(uint16_t));
    for (uint32_t rva : k_list_leas) {
        uint8_t* const at = g_base + rva;
        DWORD old;
        if (!VirtualProtect(at, 7, PAGE_EXECUTE_READWRITE, &old) ||
            !retarget_lea(at, old_list, reinterpret_cast<uintptr_t>(moved))) {
            log("wide: the list's lea at +0x%X not moved (%lu)", rva, GetLastError());
            return false;   // (only VirtualProtect can fail here: alloc_near keeps the list within reach)
        }
        VirtualProtect(at, 7, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, 7);
    }
    g_list = moved;
    const uint8_t cap[5] = {0xB8, static_cast<uint8_t>(MAX_IDS & 0xFF), static_cast<uint8_t>(MAX_IDS >> 8), 0, 0};
    write_code(g_base + RVA_TRM_CAP, cap, sizeof cap);
    g_exe = exe;
    g_load_list = reinterpret_cast<LoadListFn>(*s_list);
    g_load_more = reinterpret_cast<LoadMoreFn>(*s_more);
    if (!write_slot(s_list, reinterpret_cast<void*>(&load_list_hook)) ||
        !write_slot(s_more, reinterpret_cast<void*>(&load_more_hook))) {
        log("wide: the interface table is not writable; the list holds up to 383 still");
        return false;
    }
    g_on = true;
    log("wide: up to %d HD pictures a level (the list moved to %p, its texture array grows as it needs)", MAX_IDS,
        static_cast<void*>(moved));
    return true;
}

void hook_shaders() {
    if (!g_on) return;
    void** const slot = use_slot();
    if (!*slot) {
        log("wide: glUseProgram is not loaded yet; layers over 255 are not drawn right");
        return;
    }
    g_next_use = reinterpret_cast<UseProgramFn>(*slot);
    if (!write_slot(slot, reinterpret_cast<void*>(&use_program_hook)))
        log("wide: glUseProgram not hooked; layers over 255 are not drawn right");
}

}  // namespace wide
}  // namespace trmod
