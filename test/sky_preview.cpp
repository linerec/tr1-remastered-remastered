// The sky over Lara's Home, offline: bakes the air (src/sky_atmo.h) for some hours and weathers, draws the photographed
// dome through the very shader the game uses (src/home_sky_glsl.h) and writes pictures (BMP): an equirectangular
// panorama and two views (the sea, east; the land, west). Not one of build.ps1's tests: it needs a GPU (OpenGL 4).
//
//   cl /nologo /EHsc /O2 /Fobuild\ /Fe:build\sky_preview.exe test\sky_preview.cpp /link user32.lib gdi32.lib opengl32.lib
//   python laras_home\skyphoto.py --preview <dir>        (writes <dir>\dome_eq.rgb)
//   build\sky_preview.exe <dir>\dome_eq.rgb <out dir> [hour weather ...]   (weather: clear rain snow)
#include <windows.h>
#include <GL/gl.h>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../src/sky_atmo.h"
#include "../src/sky_events.h"
#include "../src/year_air.h"
#include "../src/home_sky_glsl.h"

using namespace trmod;
constexpr GLenum GL_TEXTURE0 = 0x84C0;

#define GLF(ret, name, ...) typedef ret(APIENTRY* name##_t)(__VA_ARGS__); static name##_t name;
GLF(GLuint, glCreateShader, GLenum)
GLF(void, glShaderSource, GLuint, GLsizei, const char* const*, const GLint*)
GLF(void, glCompileShader, GLuint)
GLF(void, glGetShaderiv, GLuint, GLenum, GLint*)
GLF(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei*, char*)
GLF(GLuint, glCreateProgram, void)
GLF(void, glAttachShader, GLuint, GLuint)
GLF(void, glLinkProgram, GLuint)
GLF(void, glGetProgramiv, GLuint, GLenum, GLint*)
GLF(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei*, char*)
GLF(void, glUseProgram, GLuint)
GLF(GLint, glGetUniformLocation, GLuint, const char*)
GLF(void, glUniform4fv, GLint, GLsizei, const float*)
GLF(void, glUniform1i, GLint, GLint)
GLF(void, glActiveTexture, GLenum)
GLF(void, glGenFramebuffers, GLsizei, GLuint*)
GLF(void, glBindFramebuffer, GLenum, GLuint)
GLF(void, glFramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint)
GLF(GLenum, glCheckFramebufferStatus, GLenum)
GLF(void, glGenVertexArrays, GLsizei, GLuint*)
GLF(void, glBindVertexArray, GLuint)
GLF(void, glGenerateMipmap, GLenum)

static void load() {
#define L(n) n = reinterpret_cast<n##_t>(wglGetProcAddress(#n)); if (!n) { printf("no %s\n", #n); exit(2); }
    L(glCreateShader) L(glShaderSource) L(glCompileShader) L(glGetShaderiv) L(glGetShaderInfoLog) L(glCreateProgram)
    L(glAttachShader) L(glLinkProgram) L(glGetProgramiv) L(glGetProgramInfoLog) L(glUseProgram) L(glGetUniformLocation)
    L(glUniform4fv) L(glUniform1i) L(glActiveTexture) L(glGenFramebuffers) L(glBindFramebuffer)
    L(glFramebufferTexture2D) L(glCheckFramebufferStatus) L(glGenVertexArrays) L(glBindVertexArray) L(glGenerateMipmap)
#undef L
}

static const char* const kVs = R"GLSL(#version 400 core
out vec2 vUV;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

static const char* const kFsHead = R"GLSL(#version 400 core
uniform sampler2D uDome;   // the photographed dome: equirectangular, top row first, as the game's sRGB values
uniform vec4 uRes;
uniform vec4 uMap;         // x first azimuth, y top elevation, z bottom (degrees)
uniform vec4 uView;        // x 0 panorama, 1 a view; y its azimuth, z its pitch (degrees), w its vertical FOV
in vec2 vUV;
out vec4 fragColor;
vec3 rk_dec(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
vec3 rk_enc(vec3 l) { return mix(l * 12.92, 1.055 * pow(l, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), l)); }
)GLSL";

static const char* const kFsMain = R"GLSL(
void main() {
    vec3 d;
    if (uView.x < .5) {
        float az = radians(uMap.x + vUV.x * 360.), el = radians(uMap.z + vUV.y * (uMap.y - uMap.z));
        d = vec3(cos(el) * sin(az), -sin(el), cos(el) * cos(az));
    } else {
        float az = radians(uView.y), pt = radians(uView.z), t = tan(radians(uView.w) * .5);
        vec3 f = vec3(cos(pt) * sin(az), -sin(pt), cos(pt) * cos(az));
        vec3 r = normalize(vec3(cos(az), 0., -sin(az)));
        vec3 up = cross(f, r);   // (y down: this points up)
        vec2 s = (vUV * 2. - 1.) * vec2(t * uRes.y / uRes.x, t);
        d = normalize(f + r * s.x - up * s.y);
    }
    float az = degrees(atan(d.x, d.z)), el = degrees(asin(clamp(-d.y, -1., 1.)));
    vec2 tuv = vec2(fract((az - uMap.x) / 360.), (uMap.y - el) / (uMap.y - uMap.z));
    vec3 c0 = textureLod(uDome, tuv, 0.).rgb;
    float det = rk_atm_detail(rk_dec(c0), rk_dec(textureLod(uDome, tuv, 4.).rgb));
    fragColor = vec4(rk_atm_sky(c0, d, det), 1.);
}
)GLSL";

static GLuint shader(GLenum kind, const std::string& src) {
    GLuint s = glCreateShader(kind);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, 0x8B81 /*GL_COMPILE_STATUS*/, &ok);
    if (!ok) {
        char log[8192] = {};
        glGetShaderInfoLog(s, sizeof log - 1, nullptr, log);
        printf("shader does not compile:\n%s\n", log);
        exit(3);
    }
    return s;
}

static void write_bmp(const char* path, int w, int h, const std::vector<uint8_t>& rgba) {
    const int stride = (w * 3 + 3) & ~3;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + stride * h;
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 24;
    std::vector<uint8_t> rows(static_cast<size_t>(stride) * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t* s = &rgba[(static_cast<size_t>(y) * w + x) * 4];
            uint8_t* d = &rows[static_cast<size_t>(y) * stride + x * 3];
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0];
        }
    FILE* f = nullptr;
    if (fopen_s(&f, path, "wb") || !f) { printf("cannot write %s\n", path); return; }
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(rows.data(), 1, rows.size(), f);
    fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 3) { printf("sky_preview <dome_eq.rgb> <out dir> [hour weather ...]\n"); return 1; }
    const int DW = 1920, DH = 512;   // (laras_home/skyphoto.py's working picture)
    std::vector<uint8_t> dome(static_cast<size_t>(DW) * DH * 3);
    FILE* f = nullptr;
    if (fopen_s(&f, argv[1], "rb") || !f || fread(dome.data(), 1, dome.size(), f) != dome.size()) {
        printf("cannot read %s\n", argv[1]);
        return 1;
    }
    fclose(f);
    std::vector<std::pair<float, std::string>> cases;
    for (int i = 3; i + 1 < argc; i += 2) cases.push_back({static_cast<float>(atof(argv[i])), argv[i + 1]});
    if (cases.empty())
        for (float h : {5.f, 6.f, 7.f, 8.5f, 12.5f, 16.f, 18.6f, 19.8f, 20.5f, 21.3f, 23.f}) cases.push_back({h, "clear"});

    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "SkyPreview";
    RegisterClassA(&wc);
    HWND wnd = CreateWindowA("SkyPreview", "", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(wnd);
    PIXELFORMATDESCRIPTOR pfd = {sizeof pfd, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    HGLRC rc = wglCreateContext(dc);
    wglMakeCurrent(dc, rc);
    load();
    printf("GL %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    const GLuint prog = glCreateProgram();
    glAttachShader(prog, shader(0x8B31 /*GL_VERTEX_SHADER*/, kVs));
    glAttachShader(prog, shader(0x8B30 /*GL_FRAGMENT_SHADER*/, std::string(kFsHead) + sky_glsl::kGlsl + kFsMain));
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, 0x8B82 /*GL_LINK_STATUS*/, &ok);
    if (!ok) { char log[4096] = {}; glGetProgramInfoLog(prog, sizeof log - 1, nullptr, log); printf("no link: %s\n", log); return 3; }
    glUseProgram(prog);
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    auto tex2d = [](int unit, GLint internal, int w, int h, GLenum fmt, GLenum type, const void* px, bool wrap) {
        GLuint t = 0;
        glActiveTexture(GL_TEXTURE0 + unit);
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, fmt, type, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap ? GL_REPEAT : 0x812F);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
        return t;
    };
    tex2d(0, GL_RGB8, DW, DH, GL_RGB, GL_UNSIGNED_BYTE, dome.data(), true);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    tex2d(2, 0x8C43 /*GL_SRGB8_ALPHA8*/, sky::kPhotoW, sky::kPhotoH, GL_RGBA, GL_UNSIGNED_BYTE, sky::kPhoto, true);
    const GLuint lut = tex2d(1, 0x881A /*GL_RGBA16F*/, sky::kSW, 2 * sky::kSH, GL_RGBA, GL_FLOAT, nullptr, true);
    glUniform1i(glGetUniformLocation(prog, "uDome"), 0);
    glUniform1i(glGetUniformLocation(prog, "uAtmLut"), 1);
    glUniform1i(glGetUniformLocation(prog, "uAtmPhoto"), 2);
    const float map[4] = {sky::kPhotoAz0, sky::kPhotoElTop, sky::kPhotoElBot, 0.f};
    glUniform4fv(glGetUniformLocation(prog, "uMap"), 1, map);

    const int OW = 1920, OH = 512, VW = 960, VH = 540;
    GLuint target = 0, fb = 0;
    glActiveTexture(GL_TEXTURE0 + 3);
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, OW, OH + VH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(0x8D40 /*GL_FRAMEBUFFER*/, fb);
    glFramebufferTexture2D(0x8D40, 0x8CE0 /*GL_COLOR_ATTACHMENT0*/, GL_TEXTURE_2D, target, 0);
    if (glCheckFramebufferStatus(0x8D40) != 0x8CD5) { printf("framebuffer not complete\n"); return 3; }

    for (const auto& c : cases) {
        const float rain = c.second == "rain" ? 1.f : 0.f, snow = c.second == "snow" ? 1.f : 0.f;
        const char* const date = getenv("SKY_DATE");   // month and day: 330. With it the sun climbs as high as on that day, and that day's cloud is up there
        const int day = date ? almanac::day_of(atoi(date) / 100, atoi(date) % 100) : 0;
        const float noon = date ? year::noon_height(day) : 0.f, cloud = date && !rain && !snow ? year::air(day, 12.f).cloud : 0.f;
        const float ov = (std::max)(sky::overcast(rain, snow), sky::dull(cloud));
        sky::Sky now, then;
        sky::Baker::once(c.first, sky::haze_of(ov), now, &then, noon);
        glActiveTexture(GL_TEXTURE0 + 1);
        glBindTexture(GL_TEXTURE_2D, lut);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sky::kSW, sky::kSH, GL_RGBA, GL_FLOAT, now.rgba.data());
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, sky::kSH, sky::kSW, sky::kSH, GL_RGBA, GL_FLOAT, then.rgba.data());
        sky::Look look;
        look.hour = c.first; look.rain = rain; look.snow = snow; look.seconds = 100.f; look.cloud = cloud; look.noon = noon; look.clouds = date ? year::clouds_there(day, 12.f) : 1.f; look.which = float(day % 97);
        look.lamps = sky::smooth(.0f, -.1f, sky::elevation(sky::sun_dir(c.first)));
        float u[21][4] = {}, haze[4];
        sky::uniforms(now, then, look, u, haze);
        sky::events(day, look.hour, u[4][3], u + 15);
        glUniform4fv(glGetUniformLocation(prog, "uAtm"), 21, u[0]);
        // the panorama on top, the two views side by side below
        const float res[4] = {1.f / OW, 1.f / OH, 0.f, 0.f};
        glUniform4fv(glGetUniformLocation(prog, "uRes"), 1, res);
        const float pano[4] = {0.f, 0.f, 0.f, 0.f};
        glUniform4fv(glGetUniformLocation(prog, "uView"), 1, pano);
        glViewport(0, VH, OW, OH);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        const float vres[4] = {1.f / VW, 1.f / VH, 0.f, 0.f};
        for (int v = 0; v < 2; ++v) {
            glUniform4fv(glGetUniformLocation(prog, "uRes"), 1, vres);
            float view[4] = {1.f, v ? 290.f : 70.f, 6.f, 62.f};
            if (const char* w = v ? getenv("SKY_VIEW") : nullptr) sscanf_s(w, "%f %f %f", view + 1, view + 2, view + 3);   // azimuth, pitch, FOV
            glUniform4fv(glGetUniformLocation(prog, "uView"), 1, view);
            glViewport(v * VW, 0, VW, VH);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        std::vector<uint8_t> px(static_cast<size_t>(OW) * (OH + VH) * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, OW, OH + VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        char path[MAX_PATH];
        sprintf_s(path, "%s\\sky_%s%05.2f_%s.bmp", argv[2], date ? date : "", c.first, c.second.c_str());
        write_bmp(path, OW, OH + VH, px);
        printf("%s  exposure %.3g  sun el %.1f az %.0f  amb %.3f %.3f %.3f  sun %.2f %.2f %.2f  haze %.2f %.2f %.2f  share %.2f\n",
               path, now.exposure, sky::elevation(now.sun) / sky::kDeg, sky::azimuth(now.sun) / sky::kDeg, now.amb.x,
               now.amb.y, now.amb.z, now.sun_c.x, now.sun_c.y, now.sun_c.z, haze[0], haze[1], haze[2], u[0][1]);
    }
    return 0;
}
