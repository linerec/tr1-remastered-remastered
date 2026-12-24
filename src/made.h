// The card's programs, made in two steps. Asking the driver whether a program is good makes it finish that one there and then; so all are
// handed over first and asked for at the end, and it works on them side by side meanwhile. And they are kept: whoever asks for the same
// words again (a level later, or the city itself when its programs were handed over at the title already) gets what is there.
// Used by city_gl, city_people, city_rooms_gl, machine_gl and year_gl; each has its own set of GL functions (Gl) and its own Maker.
#pragma once
#include <chrono>
#include <cstdint>
#ifdef TRR_SHORT
#include <functional>
#endif
#include <initializer_list>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace trmod {
void log(const char* fmt, ...);
// Both for tools/cityview.cpp. Words no driver has in its cache yet, for the time of a first start; and a line behind "#version" (NVIDIA's
// strict mode), with which every shader's log is written down, good or not.
inline std::string g_salt, g_strict;
inline bool g_side_by_side = false;           // the driver makes several at once and says when it is done (KHR_parallel_shader_compile)

// NVIDIA's driver does not finish a program when it is linked but when it is first drawn with. That was the stand of 3 to 7 s when one first came
// to Kingsmere after an update. So each is used once beforehand, in a picture of 4 x 4 points of the same formats as the game's, with three
// corners in one place: nothing is painted.
class Once {
public:
    bool off = false;                         // tools/cityview.cpp, to compare
    using Loader = void* (*)(const char*);
    void open(Loader load) {
        if (asked_) return;
        asked_ = true;
        bool all = true;
        const auto get = [&](auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(load(name)); all = all && f; };
        get(CreateFramebuffers, "glCreateFramebuffers"); get(CreateTextures, "glCreateTextures"); get(TextureStorage2D, "glTextureStorage2D");
        get(NamedFramebufferTexture, "glNamedFramebufferTexture"); get(CreateVertexArrays, "glCreateVertexArrays"); get(BindFramebuffer, "glBindFramebuffer");
        get(BindVertexArray, "glBindVertexArray"); get(UseProgram, "glUseProgram"); get(DrawArrays, "glDrawArrays"); get(DispatchCompute, "glDispatchCompute");
        get(Viewport, "glViewport"); get(GetIntegerv, "glGetIntegerv"); get(GetError, "glGetError");
        if (!all) return;
        CreateFramebuffers(1, &fb_); CreateTextures(0x0DE1, 2, t_); CreateVertexArrays(1, &vao_);
        TextureStorage2D(t_[0], 1, 0x8C43 /* sRGB, 8 bits */, 4, 4);
        TextureStorage2D(t_[1], 1, 0x81A6 /* depth, 24 bits */, 4, 4);
        NamedFramebufferTexture(fb_, 0x8CE0, t_[0], 0); NamedFramebufferTexture(fb_, 0x8D00, t_[1], 0);
        ok_ = true;
    }
    void operator()(unsigned program, bool compute) const {
        if (!ok_ || off || !program) return;
        int draw = 0, read = 0, vao = 0, was = 0, view[4] = {};
        GetIntegerv(0x8CA6, &draw); GetIntegerv(0x8CAA, &read); GetIntegerv(0x85B5, &vao); GetIntegerv(0x8B8D, &was); GetIntegerv(0x0BA2, view);
        UseProgram(program);
        if (compute) DispatchCompute(0, 0, 0);
        else {
            BindFramebuffer(0x8D40, fb_); Viewport(0, 0, 4, 4); BindVertexArray(vao_);
            DrawArrays(4, 0, 3);
            BindVertexArray(unsigned(vao)); BindFramebuffer(0x8CA9, unsigned(draw)); BindFramebuffer(0x8CA8, unsigned(read));
            Viewport(view[0], view[1], view[2], view[3]);
        }
        UseProgram(unsigned(was));
        for (int i = 0; i < 16 && GetError(); ++i) {}
    }
private:
    void(__stdcall* CreateFramebuffers)(int, unsigned*) = nullptr; void(__stdcall* CreateTextures)(unsigned, int, unsigned*) = nullptr;
    void(__stdcall* TextureStorage2D)(unsigned, int, unsigned, int, int) = nullptr; void(__stdcall* NamedFramebufferTexture)(unsigned, unsigned, unsigned, int) = nullptr;
    void(__stdcall* CreateVertexArrays)(int, unsigned*) = nullptr; void(__stdcall* BindFramebuffer)(unsigned, unsigned) = nullptr;
    void(__stdcall* BindVertexArray)(unsigned) = nullptr; void(__stdcall* UseProgram)(unsigned) = nullptr; void(__stdcall* DrawArrays)(unsigned, int, int) = nullptr;
    void(__stdcall* DispatchCompute)(unsigned, unsigned, unsigned) = nullptr; void(__stdcall* Viewport)(int, int, int, int) = nullptr;
    void(__stdcall* GetIntegerv)(unsigned, int*) = nullptr; unsigned(__stdcall* GetError)() = nullptr;
    unsigned fb_ = 0, t_[2] = {}, vao_ = 0;
    bool asked_ = false, ok_ = false;
};
inline Once g_once;

#ifdef TRR_SHORT                               // test/shortage_rig.cpp: every opening is to be like the first one of a session
inline std::vector<std::function<void()>>& forgets() { static std::vector<std::function<void()>> f; return f; }
#endif
template<class Gl> class Maker {
public:
    bool later = false;                       // program() only notes what is wanted; next() hands it over
#ifdef TRR_SHORT
    Maker(Gl& functions, const char* whose) : gl(functions), who(whose) {
        forgets().push_back([this] {
            for (auto& k : kept) if (k.second.q) gl.DeleteProgram(k.second.q);
            for (auto& s : loose) if (s.first) gl.DeleteShader(s.first);
            kept.clear(); parts.clear(); loose.clear(); shaders.clear();
        });
    }
#else
    Maker(Gl& functions, const char* whose) : gl(functions), who(whose) {}
#endif
    // A part of a program: only its words are kept here. The number is good until settle().
    unsigned shader(unsigned kind, std::initializer_list<const char*> words, const char* name) {
        Part p;
        p.kind = kind;
        p.name = name;
        p.key = stir(1469598103934665603ull, reinterpret_cast<const char*>(&kind), sizeof kind);
        for (const char* w : words) {
            p.words.emplace_back(w);
            p.key = stir(p.key, w, p.words.back().size());
        }
        if (!g_salt.empty()) p.words.push_back(g_salt);
        if (!g_strict.empty() && !p.words.empty()) p.words[0].insert(p.words[0].find('\n') + 1, g_strict);
        parts.push_back(std::move(p));
        return unsigned(parts.size());
    }
    // The program made of them, handed over now unless it was before.
    unsigned program(std::initializer_list<unsigned> of, const char* name) {
        uint64_t key = 1469598103934665603ull;
        for (unsigned i : of) if (i && i <= parts.size()) key = stir(key, reinterpret_cast<const char*>(&parts[i - 1].key), 8);
        const auto had = kept.find(key);
        if (had != kept.end()) return had->second.q;
        One whole;                                 // in the store only when it has all its parts: with half of them (no memory for the rest) it
        whole.name = name;                         // would link, count as good for the whole session, and draw nothing
        for (unsigned i : of) if (i && i <= parts.size()) whole.of.push_back(parts[i - 1]);
        One& n = kept[key];
        n = std::move(whole);
        n.q = gl.CreateProgram();
        if (!later) hand(n);
        return n.q;
    }
    // Nobody waits yet; or what wanted them was not opened after all (each close()).
    void handed() { parts.clear(); }
    // At the title, once a picture: the next one to the driver, and the next that is ready used for the first time. How many are not done yet.
    int next() {
        for (auto& k : kept) if (!k.second.of.empty()) { hand(k.second); break; }
        int n = 0;
        bool one = false;
        for (auto& k : kept) {
            One& o = k.second;
            if (o.used) continue;
            int there = o.of.empty();
            if (there && !o.done && g_side_by_side) gl.GetProgramiv(o.q, 0x91B1, &there);
            o.done = there != 0;
            if (o.done && !one) { use(o); one = true; } else ++n;
        }
        return n;
    }
    // Are these good? One that came to nothing is 0 afterwards, and the log says why. Waits for the driver where it must.
    bool settle(std::initializer_list<unsigned*> wanted) {
        parts.clear();
        const auto t = std::chrono::steady_clock::now();
        bool all = true;
        char text[3000];
        for (auto& k : kept) if (!k.second.of.empty()) hand(k.second);
        for (unsigned* w : wanted) {
            for (auto& k : kept) {
                One& n = k.second;
                if (n.q != *w) continue;
                if (!n.good) {
                    int good = 0;
                    gl.GetProgramiv(n.q, 0x8B82, &good);
                    n.good = good != 0;
                    n.done = true;
                }
                if (n.good) { use(n); break; }
                text[0] = 0;
                gl.GetProgramInfoLog(n.q, sizeof text, nullptr, text);
                log("%s: %s does not link: %s", who, n.name.c_str(), text);
                *w = 0;
                break;
            }
            all = all && *w;
        }
        for (const auto& s : loose) {
            int good = 1;
            if (!all) gl.GetShaderiv(s.first, 0x8B81, &good);
            if (!g_strict.empty()) {
                text[0] = 0;
                gl.GetShaderInfoLog(s.first, sizeof text, nullptr, text);
                if (text[0]) log("%s: %s: %s", who, s.second.c_str(), text);
            }
            if (!good) {
                text[0] = 0;
                gl.GetShaderInfoLog(s.first, sizeof text, nullptr, text);
                log("%s: %s does not compile: %s", who, s.second.c_str(), text);
            }
            gl.DeleteShader(s.first);
        }
        loose.clear();
        shaders.clear();
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
        if (s > .2) log("%s: waited %.1f s for the card's driver to make its programs", who, s);
        return all;
    }
private:
    struct Part { unsigned kind = 0; uint64_t key = 0; std::vector<std::string> words; std::string name; };
    struct One { unsigned q = 0; bool good = false, done = false, used = false, compute = false; std::string name; std::vector<Part> of; };      // of: empty once handed over
    void use(One& o) {
        if (o.used) return;
        o.used = true;
        if (!o.good) {
            int good = 0;
            gl.GetProgramiv(o.q, 0x8B82, &good);
            o.good = good != 0;
        }
        if (o.good) g_once(o.q, o.compute);
    }
    void hand(One& n) {
        for (const Part& p : n.of) {
            n.compute = n.compute || p.kind == 0x91B9;
            unsigned& s = shaders[p.key];          // several programs share a part
            if (!s) {
                std::vector<const char*> words;
                for (const std::string& w : p.words) words.push_back(w.c_str());
                loose.emplace_back(0u, p.name);
                s = loose.back().first = gl.CreateShader(p.kind);
                gl.ShaderSource(s, int(words.size()), words.data(), nullptr);
                gl.CompileShader(s);
            }
            gl.AttachShader(n.q, s);
        }
        gl.LinkProgram(n.q);
        n.of.clear();
    }
    static uint64_t stir(uint64_t h, const char* p, size_t n) {
        for (size_t i = 0; i < n; ++i) h = (h ^ uint8_t(p[i])) * 1099511628211ull;
        return h;
    }
    Gl& gl;
    const char* who;
    std::vector<Part> parts;
    std::vector<std::pair<unsigned, std::string>> loose;
    std::map<uint64_t, unsigned> shaders;
    std::map<uint64_t, One> kept;
};
}
