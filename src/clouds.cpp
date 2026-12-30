// See clouds.h.
#include "clouds.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <thread>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char* fmt, ...); namespace clouds {

namespace {
const char* const kVs = R"GLSL(#version 450 core
void main() { gl_Position = vec4(vec2(gl_VertexID & 1, gl_VertexID >> 1) * 4. - 1., 0., 1.); }
)GLSL";
// The field. C: [0] cover, how closed, rain here, showers; [1] drift (m), base, top (m); [2] eye, 1/air; [3] sun's side: toward the light of the low clouds, w which;
// [4] toward the light of the high ones; [5] sky's light, storm; [6] land's light, snow; [7] deck, dull; [8..11] light low, [12..15] high; [16] feathers, ribs, wind's way (xz);
// [17..19] glows of towns x, z, strength; [20] steps, seconds, fog, lamps; [21] shadow corner, 1/width; [22] day's own numbers, w a deck of lumps
const char* const kField = R"GLSL(#version 450 core
layout(binding = 105) uniform sampler3D uNoise;
layout(binding = 106) uniform sampler2D uMap;
layout(binding = 107) uniform sampler2D uAtmLut;
layout(binding = 108) uniform sampler2D uShade;
layout(binding = 109) uniform sampler2D uBefore;
layout(location = 0) uniform vec4 C[25];
const float R2 = 1. / 12742000.;
const float SIGMA = .072;
float sat(float x) { return clamp(x, 0., 1.); }
// x how much cloud stands here, y how tall it is, z whether it rains
vec3 field(vec2 p) {
    vec2 q = p - C[1].xy;
    vec4 m = textureLod(uMap, q / 47000., 0.);
    float n = m.r * .74 + textureLod(uMap, q / 171000. + .37, 0.).r * .26;
    if (C[22].w > .01) n = mix(n, n * .24 + textureLod(uMap, q.yx / 15500. + .19, 0.).r * .42 + textureLod(uMap, q / 5300. + .61, 0.).r * .34, C[22].w);   // a deck breaks up into lumps of a few hundred metres to three kilometres
    float c = C[0].x * 1.24 - .12, k = smoothstep(1. - c - mix(.22, .15, C[22].w), 1. - c + mix(.30, .20, C[22].w), mix(n, .5 + (n - .5) * 1.45, C[22].w));
    float cell = smoothstep(1. - C[0].w * .55, 1.02 - C[0].w * .35, m.b) * step(.01, C[0].w);
    // In fair weather there can be a bank of rising cumulus far inland
    // while the harbour stays in full sun. Anchor it in world space. The
    // shadow and reflection passes see the same volume as the sky.
    float fair=(1.-smoothstep(.31,.59,C[0].x))*(1.-C[0].y)*C[3].w*smoothstep(.08,.35,C[3].y);
    float r2=dot(p,p);
    if (fair>.01 && r2>96.e6 && r2<2025.e6) {
        float lumps=textureLod(uMap,q.yx/10700.+.13,0.).r;
        float w=fair*smoothstep(96.e6,295.e6,r2)*(1.-smoothstep(680.e6,2025.e6,r2));
        float bank=smoothstep(.47,.74,.29*m.g+.32*m.r+.39*lumps)*w;
        k=max(k,bank);
        m.g=max(m.g,bank);
    }
    return vec3(max(k, cell), max(mix(m.g, .55, C[0].y), cell), max(cell, C[0].z));
}
float dens(vec3 p, float h, vec3 f, float fine) {
    if (f.x <= .004 || h <= 0. || h >= 1.) return 0.;
    // how much of the noise is cloud at this height: most just over the flat base, less and less towards the top, so that they end in domes
    float top = mix(.24, 1., mix(f.y * f.x, .8, C[22].w * .8)), flat_ = mix(.035, .14, C[0].y), x = h / top;
    if (x >= 1.) return 0.;
    float shape = pow(1. - x, mix(1.10, .34, C[0].y));      // heaps; the lumps of a deck are domes: only their middles reach the top
    if (C[22].w > .01) shape = mix(shape, sat(1. - (.50 * x * x + .12 * x) / max(f.x, .05)), C[22].w);
    float fair=(1.-smoothstep(.31,.59,C[0].x))*(1.-C[0].y)*C[3].w*smoothstep(.08,.35,C[3].y)*smoothstep(96.e6,295.e6,dot(p.xz,p.xz));
    shape=mix(shape,sqrt(max(0.,1.-x*x))*(1.-.29*x),fair);
    float prof = smoothstep(0., flat_, h) * shape * f.x * mix(.86, 1., max(C[0].y, f.z * .6));
    if (prof <= 0.) return 0.;
    vec3 q = p - vec3(C[1].x, C[20].y * .8, C[1].y);
    q.xz += C[16].zw * h * 520.;
    if (fine > 0.) { vec3 u = q / 2700.; q += (vec3(textureLod(uNoise, u, 0.).g, textureLod(uNoise, u.zxy + .37, 0.).g, textureLod(uNoise, u.yzx + .71, 0.).g) - .5) * vec3(300., 190., 300.) * fine; }    // the unrest at its rim
    float n = textureLod(uNoise, q / vec3(5400., 4300., 5400.), 0.).r;
    n = mix(n, .60 + .40 * n, C[0].y * .8);
    float d = sat((n - 1. + prof) / max(prof, .24) * 1.18);  // where little of it is cloud, that little is thin: no skins of glass round it
    if (d <= 0.) return 0.;
    if (fine > 0.) {
        vec3 w = q / 1150.;
        float e = textureLod(uNoise, w, 0.).g * .60 + textureLod(uNoise, w * 3.1 + .31, 0.).g * .40;
        if (fine > .97) e = e * .78 + textureLod(uNoise, w * 8.3 + .57, 0.).g * .22;
        e = sat((e - .30) * 1.9); e = mix(1. - e, e, sat(h * 6.));            // wisps under the base, billows above it
        float k = mix(.90, .74, smoothstep(0., .22, h)) * fine * (1. - .5 * C[0].y) * (1. - .45 * d);
        d = sat((d - (1. - e) * k) / (1. - k));
    }
    return d * mix(.7, 1.25, h);
}
float high_of(vec3 p) { return p.y + dot(p.xz - C[2].xz, p.xz - C[2].xz) * R2; }
float layer(float y) { return (y - C[1].z) / (C[1].w - C[1].z); }
// Where a ray upwards reaches a height.
float reach(float dy, float from, float to) { float a = R2 * (1. - dy * dy); return 2. * (to - from) / (dy + sqrt(max(dy * dy + 4. * a * (to - from), 1e-12))); }
float hg(float c, float g) { float q = 1. + g * g - 2. * g * c; return .0795775 * (1. - g * g) / (q * sqrt(q)); }
)GLSL";
const char* const kShadeFs = R"GLSL(
out vec4 o;
void main() {
    vec2 p = C[21].xy + gl_FragCoord.xy / 1024. / C[21].z;
    vec3 s = C[3].xyz; s = normalize(vec3(s.x, max(s.y, .045), s.z));
    float t0 = C[1].z / s.y, t1 = C[1].w / s.y, tau = 0.;
    const int N = 40;
    for (int i = 0; i < N; ++i) {
        vec3 q = vec3(p.x, 0., p.y) + s * mix(t0, t1, (float(i) + .5) / float(N));
        tau += dens(q, (float(i) + .5) / float(N), field(q.xz), 0.);
    }
    o = vec4(exp(-tau * SIGMA * .55 * (C[1].w - C[1].z) / float(N) / max(s.y, .12)));
}
)GLSL";
// The beams, from the eye outwards: how much of the damp air is lit through the gaps, less the mean of the whole, summed up to each distance.
const char* const kBeamsCs = R"GLSL(
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 7, rg16f) writeonly uniform image3D uTo;
layout(location = 30) uniform vec4 G;                      // the first row, haze (1/m), how high it reaches, -
void main() {
    ivec3 size = imageSize(uTo); ivec2 g = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, int(G.x)); if (g.y >= size.y) return;
    float az = (float(g.x) + .5) / float(size.x) * 6.2831853, v = (float(g.y) + .5) / float(size.y) * 2. - 1., el = v * abs(v) * 1.5707963;
    vec3 ray = vec3(cos(el) * sin(az), sin(el), cos(el) * cos(az)), eye = C[2].xyz; vec2 lean = C[3].xz / max(C[3].y, .045);
    float mean = textureLod(uShade, vec2(.5), 9.).r, sum = 0., lit = 0., all = 1e-3, a0 = 0.;
    for (int k = 0; k < size.z; ++k) {
        float a1 = (float(k) + .5) / float(size.z);
        for (int i = 0; i < 6; ++i) {
            float a = mix(a0, a1, (float(i) + .5) / 6.), t = 32000. * a * a, ds = 32000. * 2. * a * (a1 - a0) / 6.; vec3 p = eye + ray * t; float y = high_of(p);
            if (y > C[1].z) continue;
            vec2 at = (p.xz - lean * p.y - C[21].xy) * C[21].z, e = abs(at - .5);
            float l = mix(mean, textureLod(uShade, at, clamp(log2(ds / 90.), 0., 3.)).r, 1. - smoothstep(.42, .5, max(e.x, e.y))), w = exp(-max(y, 0.) / G.z - t * G.y * .5) * ds;
            sum += (l - mean) * w; lit += l * w; all += w;
        }
        a0 = a1; imageStore(uTo, ivec3(g, k), vec4(sum * G.y, lit / all / max(mean, .04), 0., 0.));
    }
}
)GLSL";
const char* const kSkyFs = R"GLSL(
out vec4 o;
vec3 atmo(vec3 d) {
    float l = asin(clamp(d.y, -1., 1.)) * .63661977, v = .5 + .5 * sign(l) * sqrt(abs(l)), h = float(textureSize(uAtmLut, 0).y) * .5;
    return textureLod(uAtmLut, vec2(atan(d.x, d.z) * .15915494, clamp(v * h, .5, h - .5) / (2. * h)), 0.).rgb;
}
// The sun's light as it comes there: further towards it, it stands higher.
vec3 light_low(vec3 d, float t) { float x = clamp(dot(d.xz, C[3].xz) * t / 111200. * 1.5 + 1.5, 0., 2.999); int i = int(x); return mix(C[8 + i].rgb, C[9 + i].rgb, x - float(i)); }
vec3 light_high(vec3 d, float t) { float x = clamp(dot(d.xz, C[4].xz) * t / 111200. * 1.5 + 1.5, 0., 2.999); int i = int(x); return mix(C[12 + i].rgb, C[13 + i].rgb, x - float(i)); }
// Light that has been turned many times on its way: each time weaker, wider spread, and less held back.
float turned(float tau, float c) {
    float s = 0., a = 1., b = 1., g = 1.;
    for (int i = 0; i < 4; ++i) { s += b * mix(hg(c, -.22 * g), hg(c, .78 * g), .72) * exp(-tau * a); a *= .33; b *= .62; g *= .55; }
    return s;
}
float toward(vec3 p, vec3 s) {
    float tau = 0., step_ = 42., t = 0.;
    for (int i = 0; i < 6; ++i) {
        vec3 q = p + s * (t + step_ * .5); float h = layer(high_of(q));
        if (h > 1. || h < 0.) break;
        tau += dens(q, h, field(q.xz), i < 2 ? .8 : 0.) * step_; t += step_; step_ *= 2.05;
    }
    return tau * SIGMA;
}
void main() {
    vec2 uv = gl_FragCoord.xy / C[23].xy;
    float az = uv.x * 6.2831853, el = uv.y * uv.y * 1.6057029 - .0349066;
    vec3 d = vec3(cos(el) * sin(az), sin(el), cos(el) * cos(az)), eye = vec3(C[2].x, C[2].y, C[2].z);
    float dy = max(d.y, -.012);
    vec3 air = mix(atmo(vec3(d.x, max(d.y, .0), d.z)), C[7].rgb * (1. + 1.2 * max(d.y, 0.)), C[7].w * .85);
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))) + C[23].z);
    float t0 = reach(dy, eye.y, C[1].z), t1 = min(reach(dy, eye.y, C[1].w), 135000.), c = dot(d, C[3].xyz);
    vec3 sum = vec3(0.); float left = 1., where = 0., weight = 0.;
    if (t0 < t1) {
        int n = int(C[20].x); float grow = pow(t1 / t0, 1. / float(n)), t = t0 * pow(grow, grain);
        for (int i = 0; i < n && left > .012 && t < t1; ++i) {
            float ds = t * (grow - 1.); vec3 p = eye + d * t; float y = high_of(p), h = layer(y); vec3 f = field(p.xz);
            float q = dens(p, h, f, 1. - smoothstep(14000., 42000., t)) * (1. - smoothstep(70000., 120000., t));
            if (q > .002) {
                float tau = toward(p, C[3].xyz), ext = q * SIGMA, through = exp(-ext * ds);
                float roof = exp(-(1. - h) * f.x * mix(1.1, 2.6, C[0].y) - f.z * (1. - h) * .9);
                vec3 lit = light_low(d, t) * turned(tau, c) * 1.60 * mix(1. - .72 * exp(-q * 5.), 1., smoothstep(.35, .95, c));      // thin rims are dim but towards the light
                vec3 round_ = mix(C[5].rgb, vec3(dot(C[5].rgb, vec3(.2126, .7152, .0722))), .5);
                lit += round_ * (.34 + .80 * roof) + C[6].rgb * (1. - h) * (.30 + .25 * (1. - f.x));
                for (int k = 17; k < 20; ++k) { vec2 g = p.xz - C[k].xy; lit += vec3(1., .50, .19) * C[k].z / (1. + dot(g, g) / 3.2e6) * (1. - h) * (1. - h); }
                float day=(1.-smoothstep(.33,.61,C[0].x))*(1.-C[0].y)*C[3].w*smoothstep(.12,.48,C[3].y);
                lit*=mix(vec3(1.),mix(vec3(.72,.81,1.05),vec3(1.34,1.29,1.23),smoothstep(.035,.47,h)),day);
                float w = left * (1. - through);
                sum += w * lit; where += w * t; weight += w; left *= through;
            }
            t += ds;
        }
    }
    float far_ = weight > 0. ? where / weight : 60000., veil = exp(-far_ * C[2].w);
    // under a closed sky the last of it is closed too
    float gone = 1. - left; sum = sum * veil + air * gone * (1. - veil);
    gone *= mix(1., .55 + .45 * veil, 1. - C[7].w); sum *= mix(1., .55 + .45 * veil, 1. - C[7].w); left = 1. - gone;
    // Out of falling snow no blue comes: the flakes between here and the cloud, and the white land under it, make all of it one pale light.
    float white_ = smoothstep(.02, .35, C[6].w) * C[7].w * .92; sum = mix(sum, vec3(.975, .995, 1.02) * dot(sum, vec3(.2126, .7152, .0722)) * 1.22, white_);
    // rain hanging from a cloud, grey and slanting
    if (C[0].w > .01) {
        float end = min(t0, 46000.), hang = 0.; vec3 dim = C[5].rgb * .62 + C[7].rgb * .10;
        for (int i = 0; i < 18; ++i) {
            float a = (float(i) + grain) / 18., t = 900. + (end - 900.) * a * a, ds = (end - 900.) * 2. * a / 18.; vec3 p = eye + d * t;
            float y = high_of(p); if (y < 0. || y > C[1].z * 1.12) continue;
            vec2 q = p.xz + C[16].zw * (C[1].z - y) * .55; vec3 f = field(q);
            float streak = .55 + .9 * textureLod(uNoise, vec3(q / 1900., y / 26000.).xzy, 0.).g;
            hang += f.z * f.x * streak * ds * .00026 * exp(-t * C[2].w * .6);
        }
        float a = 1. - exp(-hang); sum = dim * a + sum * (1. - a); left *= 1. - a;
    }
    // the ribs of the middle height, and the feathers of ice
    vec3 behind = vec3(0.); float open = 1.; float ch = dot(d, C[4].xyz);
    if (d.y > -.01) {
        if (C[16].y > .01) {
            float t = reach(dy, eye.y, 4700.); vec3 p = eye + d * t; vec2 q = p.xz - C[1].xy * 1.5;
            vec4 m = textureLod(uMap, q.yx / 61000. + C[22].xy, 0.);
            float patch_ = smoothstep(1. - C[16].y * .8, 1.15 - C[16].y * .5, m.r);
            vec2 w = q + 900. * (m.gb - .5); float rib = textureLod(uNoise, vec3(w.x / 7600. + w.y / 2100., .21, w.y / 7600. - w.x / 4300.), 0.).r, fine = textureLod(uNoise, vec3(w / 2500., .6).xzy, 0.).g;
            float a = 1. - exp(-1.9 * patch_ * smoothstep(.42, .82, rib * .62 + fine * .5));
            a *= exp(-t * C[2].w * .7) * smoothstep(-.005, .03, d.y);
            vec3 l = (light_high(d, t) * turned(.9 * a, ch) + light_low(d, t) * turned(1.8 * a, ch)) * .42 + C[5].rgb * .8;
            behind += a * l * open; open *= 1. - a;
        }
        if (C[16].x > .01) {
            float t = reach(dy, eye.y, 8300.); vec3 p = eye + d * t; vec2 q = p.xz - C[1].xy * 2.2;
            // long threads that bend with the unrest of the air there, thick where a patch of them stands
            vec4 m = textureLod(uMap, q / 96000. + C[22].zy, 0.), e = textureLod(uMap, q / 31000. + C[22].yx, 0.);
            vec2 way = normalize(C[22].xy - .47); float u = dot(q, way) + 1500. * (e.g - .5), v = dot(q, vec2(-way.y, way.x)) + 2600. * (m.g - .5);
            float th = textureLod(uNoise, vec3(u / 70000., v / 5200., .23), 0.).g * .50 + textureLod(uNoise, vec3(u / 31000., v / 2100., .61), 0.).g * .32 + textureLod(uNoise, vec3(u / 12000., v / 760., .87), 0.).g * .18;
            float patch_ = smoothstep(1. - C[16].x * .95, 1.45 - C[16].x * .55, m.a * .8 + e.b * .3);
            float a = patch_ * smoothstep(.12, .62, th - .30 * (1. - patch_));
            a = .72 * (1. - exp(-1.5 * a)) * smoothstep(-.004, .035, d.y) * exp(-t * C[2].w * .5);
            vec3 l = light_high(d, t) * (hg(ch, .55) * .75 + .042) + C[5].rgb * .45;
            behind += a * l * open; open *= 1. - a;
        }
    }
    sum += behind * left; left *= open;
    if (C[17].z > .0005) {                                 // by night: the light of the towns in the damp air over them
        float glow = 0., last = 0.;
        for (int i = 0; i < 9; ++i) {
            float t = 260. * pow(1.62, float(i) + grain), ds = t - last; last = t; vec3 p = eye + d * t; float y = high_of(p), g_ = 0.;
            for (int k = 17; k < 20; ++k) { vec2 g = p.xz - C[k].xy; g_ += C[k].z / (1. + dot(g, g) / 1.5e6 + pow(dot(g, g) / 6.e6, 2.)); }
            glow += g_ * ds * exp(-max(y, 0.) / 620.) * exp(-t * C[2].w * .8);
        }
        sum += vec3(1., .56, .27) * glow * (2.4e-4 + 1.6 * C[2].w) * (.35 + .65 * left);
    }
    o = vec4(max(sum, vec3(0.)), 1. - left);
    if (C[23].w < 1.) {                                    // what was seen there a moment ago, by where it has drifted to since
        float rise = C[1].z + .3 * (C[1].w - C[1].z) - eye.y, t = reach(dy, 0., rise); vec3 q = d * t + C[24].xyz; q /= length(q);
        vec4 b = textureLod(uBefore, vec2(atan(q.x, q.z) * .15915494, sqrt(clamp((asin(clamp(q.y, -1., 1.)) + .0349066) / 1.6057029, 0., 1.))), 0.);
        o = mix(b, o, C[23].w);
    }
}
)GLSL";

struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage2D, unsigned, int, unsigned, int, int) F(void, TextureStorage3D, unsigned, int, unsigned, int, int, int)
    F(void, TextureSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void*) F(void, TextureSubImage3D, unsigned, int, int, int, int, int, int, int, unsigned, unsigned, const void*)
    F(void, TextureParameteri, unsigned, unsigned, int) F(void, GenerateTextureMipmap, unsigned) F(void, DeleteTextures, int, const unsigned*) F(void, BindTextureUnit, unsigned, unsigned)
    F(void, CreateFramebuffers, int, unsigned*) F(void, NamedFramebufferTexture, unsigned, unsigned, unsigned, int) F(void, DeleteFramebuffers, int, const unsigned*) F(void, BindFramebuffer, unsigned, unsigned)
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, DrawArrays, unsigned, int, int)
    F(void, Viewport, int, int, int, int) F(void, Scissor, int, int, int, int) F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned)
    F(void, GetIntegerv, unsigned, int*) F(void, GetIntegeri_v, unsigned, unsigned, int*) F(void, GetBooleanv, unsigned, unsigned char*) F(void, ColorMask, unsigned char, unsigned char, unsigned char, unsigned char)
    F(void, PixelStorei, unsigned, int) F(void, ActiveTexture, unsigned) F(void, BindSampler, unsigned, unsigned) F(unsigned, GetError)
    F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*)
    F(void, GetShaderInfoLog, unsigned, int, int*, char*) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*)
    F(void, GetProgramInfoLog, unsigned, int, int*, char*) F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned) F(int, GetUniformLocation, unsigned, const char*)
    F(void, BindImageTexture, unsigned, unsigned, int, unsigned char, int, unsigned, unsigned) F(void, DispatchCompute, unsigned, unsigned, unsigned) F(void, MemoryBarrier, unsigned)
    F(void, ProgramUniform4fv, unsigned, int, int, const float*) F(void, ProgramUniform1i, unsigned, int, int)
#undef F
    bool load(Loader l) {
        bool all = true;
        const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) { log("clouds: no %s", n); all = false; } };
#define G(n) get(n, "gl" #n);
        G(CreateTextures) G(TextureStorage2D) G(TextureStorage3D) G(TextureSubImage2D) G(TextureSubImage3D) G(TextureParameteri) G(GenerateTextureMipmap) G(DeleteTextures) G(BindTextureUnit)
        G(CreateFramebuffers) G(NamedFramebufferTexture) G(DeleteFramebuffers) G(BindFramebuffer) G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(DrawArrays) G(Viewport) G(Scissor)
        G(Enable) G(Disable) G(IsEnabled) G(GetIntegerv) G(GetIntegeri_v) G(GetBooleanv) G(ColorMask) G(PixelStorei) G(ActiveTexture) G(BindSampler) G(GetError)
        G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog) G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader)
        G(BindImageTexture) G(DispatchCompute) G(MemoryBarrier) G(DeleteProgram) G(UseProgram) G(GetUniformLocation) G(ProgramUniform4fv) G(ProgramUniform1i)
#undef G
        return all;
    }
} gl;

// The noise: made once by a worker.
constexpr int kN = 128, kM = 512;
struct Made { std::vector<uint8_t> body, map; std::atomic<bool> ready{false}; std::atomic<bool> begun{false}; } g_made;
uint32_t mixed(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
float rnd(int x, int y, int z, uint32_t s) { return mixed(mixed(mixed(uint32_t(x) + s * 7919u) + uint32_t(y) * 31u) + uint32_t(z) * 131u) * (1.f / 4294967296.f); }
float curve(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
float grad(int x, int y, int z, float a, float b, float c, uint32_t s) {
    static const float g[12][3] = {{1,1,0},{-1,1,0},{1,-1,0},{-1,-1,0},{1,0,1},{-1,0,1},{1,0,-1},{-1,0,-1},{0,1,1},{0,-1,1},{0,1,-1},{0,-1,-1}};
    const float* v = g[mixed(mixed(mixed(uint32_t(x) + s) + uint32_t(y) * 57u) + uint32_t(z) * 113u) % 12u];
    return v[0] * a + v[1] * b + v[2] * c;
}
// both come round again after n
float perlin(float x, float y, float z, int n, uint32_t s) {
    const int i = int(std::floor(x)), j = int(std::floor(y)), k = int(std::floor(z)); const float a = x - i, b = y - j, c = z - k, u = curve(a), v = curve(b), w = curve(c);
    const auto at = [&](int p, int q, int r) { return grad(wrap(i + p, n), wrap(j + q, n), wrap(k + r, n), a - p, b - q, c - r, s); };
    const auto line = [&](int q, int r) { return at(0, q, r) * (1 - u) + at(1, q, r) * u; };
    return (line(0, 0) * (1 - v) + line(1, 0) * v) * (1 - w) + (line(0, 1) * (1 - v) + line(1, 1) * v) * w;
}
struct Cells {
    int n; std::vector<float> p;
    Cells(int size, uint32_t s) : n(size), p(size_t(size) * size * size * 3) { for (int k = 0, o = 0; k < n; ++k) for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) for (int c = 0; c < 3; ++c) p[o++] = rnd(i, j, k, s + c * 17u); }
    float at(float x, float y, float z) const {          // 1 at a middle, 0 between
        x *= n; y *= n; z *= n; const int i = int(x), j = int(y), k = int(z); float best = 9;
        for (int c = -1; c < 2; ++c) for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a) {
            const float* q = &p[(size_t(wrap(k + c, n)) * n + wrap(j + b, n)) * n * 3 + size_t(wrap(i + a, n)) * 3];
            const float u = i + a + q[0] - x, v = j + b + q[1] - y, w = k + c + q[2] - z; best = (std::min)(best, u * u + v * v + w * w);
        }
        return (std::max)(0.f, 1 - std::sqrt(best));
    }
};
uint8_t byte(float v) { return uint8_t((std::min)(255.f, (std::max)(0.f, v * 255.f + .5f))); }
void even(std::vector<float>& f) {                       // each value as often as any other: a share of the sky is then exactly that share
    std::vector<uint32_t> o(f.size()); for (size_t i = 0; i < o.size(); ++i) o[i] = uint32_t(i);
    std::sort(o.begin(), o.end(), [&](uint32_t a, uint32_t b) { return f[a] < f[b]; });
    for (size_t i = 0; i < o.size(); ++i) f[o[i]] = (i + .5f) / o.size();
}
void make() {
    std::vector<uint8_t> body(size_t(kN) * kN * kN * 2), map(size_t(kM) * kM * 4);
    const Cells w4(4, 11), w8(8, 23), w16(16, 37), w32(32, 53);
    std::vector<float> low(size_t(kN) * kN * kN); std::atomic<int> next{0};
    const auto slab = [&] {
        for (int k; (k = next++) < kN;) for (int j = 0; j < kN; ++j) for (int i = 0; i < kN; ++i) {
            const float x = (i + .5f) / kN, y = (j + .5f) / kN, z = (k + .5f) / kN; const size_t o = (size_t(k) * kN + j) * kN + i;
            float p = 0, a = 1; for (int f = 4, q = 0; q < 4; ++q, f *= 2, a *= .55f) p += a * perlin(x * f, y * f, z * f, f, 71u + q);
            const float c4 = w4.at(x, y, z), c8 = w8.at(x, y, z), c16 = w16.at(x, y, z), c32 = w32.at(x, y, z);
            const float cells = c4 * .44f + c8 * .32f + c16 * .24f, soft = (std::min)(1.f, (std::max)(0.f, .5f + .62f * p));
            low[o] = soft * (.45f + .55f * cells) + cells * .55f;                 // billows with the unrest of air
            body[o * 2 + 1] = byte((c8 * .5f + c16 * .32f + c32 * .18f) * 1.25f);
        }
    };
    { std::thread a(slab), b(slab), c(slab); slab(); a.join(); b.join(); c.join(); }
    even(low); for (size_t i = 0; i < low.size(); ++i) body[i * 2] = byte(low[i]);
    std::vector<float> ch[4]; for (auto& c : ch) c.resize(size_t(kM) * kM);
    const Cells m6(6, 5), m13(13, 9), m5(5, 91), m9(9, 77);
    const auto fbm = [](float x, float y, int f, int oct, float gain, uint32_t s) { float r = 0, a = 1; for (int q = 0; q < oct; ++q, f *= 2, a *= gain) r += a * perlin(x * f, y * f, .37f * f + .5f, f, s + q); return r; };
    for (int j = 0; j < kM; ++j) for (int i = 0; i < kM; ++i) {
        const float x = (i + .5f) / kM, y = (j + .5f) / kM; const size_t o = size_t(j) * kM + i;
        ch[0][o] = fbm(x, y, 5, 5, .52f, 301) + .85f * m13.at(x, y, .3f) + .55f * m6.at(x, y, .6f);
        ch[1][o] = fbm(x, y, 7, 3, .5f, 411) + .5f * m13.at(x, y, .3f);
        ch[2][o] = m5.at(x, y, .5f) + .22f * fbm(x, y, 11, 4, .55f, 503);
        const float bend = fbm(x, y, 3, 3, .5f, 601), u = x + .10f * bend, v = y + .06f * fbm(x, y, 4, 2, .5f, 607);          // feathers: long threads that bend
        const auto thread_ = [&](int f, uint32_t s) { return perlin(wrap(int(u * 4096), 4096) / 4096.f * f * 1.f, wrap(int(v * 4096), 4096) / 4096.f * f * 5.f, .5f, f * 5, s); };
        ch[3][o] = .8f * fbm(x, y, 4, 3, .5f, 613) + .42f * thread_(5, 617) + .30f * thread_(11, 619) + .16f * thread_(23, 631);
    }
    for (int c = 0; c < 4; ++c) { even(ch[c]); for (size_t i = 0; i < ch[c].size(); ++i) map[i * 4 + c] = byte(ch[c][i]); }
    g_made.body.swap(body); g_made.map.swap(map); g_made.ready = true;
}

constexpr int kStrip = 128, kShade = 1024, kBeams[3] = {1024, 160, 32};     // a strip of the sky a frame
struct State { float lit = 1e-5f, lit_of[2] = {1e-5f, 1e-5f};
    unsigned noise = 0, map = 0, sky[2] = {}, shade = 0, beams = 0, fb = 0, vao = 0, p_sky = 0, p_shade = 0, p_beams = 0;
    int width = 0, height = 0, strips = 1, strip = 0, into = 0; bool ok = false, any = false, failed = false, fading = false;
    double drift[2] = {}, was = -1, faded = 0, look = 0; float drawn[2][4] = {}, now[4] = {}, c[25][4] = {}, key[6] = {};
    double drift_of[2][2] = {}, shade_at[2] = {}; float shadow[25][4] = {};
    float set[8][4] = {}; unsigned frame = 0;
    std::map<unsigned, std::vector<int>> places; std::vector<uint8_t> body, map8; float here = 1;
} s;

unsigned program(const char* body, const char* name) {
    const auto one = [&](unsigned kind, std::vector<const char*> t) {
        const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, int(t.size()), t.data(), nullptr); gl.CompileShader(q);
        int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("clouds: %s does not compile: %s", name, l); } return q;
    };
    const bool alone = body == kBeamsCs;                    // no picture: only sums
    const unsigned v = alone ? 0 : one(0x8B31, {kVs}), f = one(alone ? 0x91B9 : 0x8B30, {kField, body}), p = gl.CreateProgram(); if (v) gl.AttachShader(p, v); gl.AttachShader(p, f); gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("clouds: %s does not link: %s", name, l); }
    if (v) gl.DeleteShader(v); gl.DeleteShader(f); if (!ok) { gl.DeleteProgram(p); return 0; } return p;
}
unsigned texture(unsigned format, int w, int h, int levels, bool round, bool roundv) {
    unsigned t = 0; gl.CreateTextures(0x0DE1, 1, &t); gl.TextureStorage2D(t, levels, format, w, h);
    gl.TextureParameteri(t, 0x2801, levels > 1 ? 0x2703 : 0x2601); gl.TextureParameteri(t, 0x2800, 0x2601); gl.TextureParameteri(t, 0x2802, round ? 0x2901 : 0x812F); gl.TextureParameteri(t, 0x2803, roundv ? 0x2901 : 0x812F); return t;
}
bool prepare(int tier) {
    if (s.ok) return true; if (s.failed || !g_made.ready) return false;
    s.width = tier >= 3 ? 8192 : tier == 2 ? 4096 : 2048; s.height = tier >= 3 ? 1536 : tier == 2 ? 1024 : 512; s.strips = s.width / kStrip;
    int align = 4; gl.GetIntegerv(0x0CF5, &align); int pbo = 0; gl.GetIntegerv(0x88EF, &pbo); gl.PixelStorei(0x0CF5, 1);
    if (pbo) { gl.PixelStorei(0x0CF5, align); return false; }                     // somebody's buffer stands there: the next frame then
    gl.CreateTextures(0x806F, 1, &s.noise); gl.TextureStorage3D(s.noise, 1, 0x822B /*RG8*/, kN, kN, kN); gl.TextureSubImage3D(s.noise, 0, 0, 0, 0, kN, kN, kN, 0x8227, 0x1401, g_made.body.data());
    for (unsigned w : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(s.noise, w, 0x2901); gl.TextureParameteri(s.noise, 0x2801, 0x2601); gl.TextureParameteri(s.noise, 0x2800, 0x2601);
    s.map = texture(0x8058, kM, kM, 1, true, true); gl.TextureSubImage2D(s.map, 0, 0, 0, kM, kM, 0x1908, 0x1401, g_made.map.data()); gl.PixelStorei(0x0CF5, align);
    for (auto& t : s.sky) t = texture(0x881A, s.width, s.height, 8, true, false); s.shade = texture(0x8229, kShade, kShade, 11, false, false);
    gl.CreateFramebuffers(1, &s.fb); gl.CreateVertexArrays(1, &s.vao); s.p_sky = program(kSkyFs, "the sky"); s.p_shade = program(kShadeFs, "their shadows"); s.p_beams = program(kBeamsCs, "the beams");
    gl.CreateTextures(0x806F, 1, &s.beams); gl.TextureStorage3D(s.beams, 1, 0x822F /*RG16F*/, kBeams[0], kBeams[1], kBeams[2]); gl.TextureParameteri(s.beams, 0x2801, 0x2601); gl.TextureParameteri(s.beams, 0x2800, 0x2601);
    gl.TextureParameteri(s.beams, 0x2802, 0x2901); gl.TextureParameteri(s.beams, 0x2803, 0x812F); gl.TextureParameteri(s.beams, 0x8072, 0x812F);
    s.ok = s.p_sky && s.p_shade && s.p_beams; s.failed = !s.ok; s.body.swap(g_made.body); s.map8.swap(g_made.map); g_made.begun = false; g_made.ready = false;
    if (s.ok) log("clouds: a sky of %d x %d", s.width, s.height);
    return s.ok;
}
float ease(float a, float b, float x) { x = (std::min)(1.f, (std::max)(0.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }
float chance(int day, uint32_t which) { return rnd(day, int(which), 3, 977u); }

// Everything the painter has to know about this moment.
void reckon(const Air& a) {
    auto& c = s.c; const auto put = [&](int i, float x, float y, float z, float w) { c[i][0] = x; c[i][1] = y; c[i][2] = z; c[i][3] = w; };
    const float h1 = chance(a.day, 1), h2 = chance(a.day, 2), h3 = chance(a.day, 3);
    const float fair = h1 < .14f ? .05f : .15f + .27f * h2, cover = (std::min)(1.f, (std::max)(fair * (1 - a.cover) + .84f * a.cover, a.dull * 1.02f));
    const float deck = ease(.34f, .56f, cover) * (1 - a.dull) * (1 - a.storm);
    const float wet = (std::max)(a.rain, a.dull), base = 1080.f - 430.f * wet - 130.f * a.storm, deep = 1500.f - 800.f * deck + 700.f * a.shower - 350.f * a.dull * (1 - a.rain) + 1300.f * a.storm;
    put(0, cover, a.dull, a.rain, (std::max)(a.shower, a.storm * .8f) * (1 - a.dull * .5f));
    put(1, float(std::fmod(s.drift[0], 47000. * 171.)), float(std::fmod(s.drift[1], 47000. * 171.)), base, base + deep);
    put(2, a.eye[0], a.eye[1], a.eye[2], (std::min)(4.f, .55f + .45f * a.haze) / 66000.f + a.fog / 9000.f);
    const auto height = [](const float* d) { return std::asin((std::max)(-1.f, (std::min)(1.f, -d[1]))) * 57.29578f; };
    const float se = height(a.sun); const bool low = se > -2.1f, high = se > -4.6f;
    const float* l = low ? a.sun : a.moon; put(3, l[0], -l[1], l[2], low ? 1.f : 0.f);
    l = high ? a.sun : a.moon; put(4, l[0], -l[1], l[2], high ? 1.f : 0.f);
    put(5, a.amb[0], a.amb[1], a.amb[2], a.storm); put(6, a.land[0], a.land[1], a.land[2], a.snow); put(7, a.deck[0], a.deck[1], a.deck[2], a.dull);
    for (int i = 0; i < 4; ++i) {
        // a full moon is a four hundred thousandth of the sun: the painted night keeps it for the ground; at the eye's own measure clouds are a dim blue grey
        const float dim[3] = {a.moonc[0] * .20f, a.moonc[1] * .24f, a.moonc[2] * .31f}, *p = low ? a.low[i] : dim; put(8 + i, p[0], p[1], p[2], 0); p = high ? a.high[i] : dim; put(12 + i, p[0], p[1], p[2], 0);
    }
    const float n = (std::max)(.2f, std::hypot(a.from[0], a.from[1]));
    put(16, a.feather * (.35f + .75f * h3), a.ribs * (h2 < .45f ? .25f + .5f * h1 : .7f + .5f * h1), -a.from[0] / n, -a.from[1] / n);
    const float lit = .062f * a.lamps * ease(-1.f, -8.f, se);
    put(17, 600, 560, lit, 0); put(18, 2460, 4200, lit * 1.6f, 0); put(19, -5800, 1800, lit * .7f, 0);
    put(20, a.tier >= 3 ? 128.f : a.tier == 2 ? 80.f : 48.f, float(std::fmod(a.seconds * 1.1, 4300. * 64.)), a.fog, a.lamps);
    put(21, -18500, -17000, 1.f / 40000.f, 0);
    put(22, chance(a.day, 5), chance(a.day, 6), chance(a.day, 7), deck); put(23, float(s.width), float(s.height), 0, 0);
}
// The same field without the card, for what must know whether the sun is out (GLSL: field, dens without the fine noise, the shadows).
float round2(const std::vector<uint8_t>& t, float u, float v, int c) {
    u = (u - std::floor(u)) * kM - .5f; v = (v - std::floor(v)) * kM - .5f; const int i = int(std::floor(u)), j = int(std::floor(v)); const float a = u - i, b = v - j;
    const auto at = [&](int x, int y) { return t[(size_t(wrap(y, kM)) * kM + wrap(x, kM)) * 4 + c] / 255.f; };
    return (at(i, j) * (1 - a) + at(i + 1, j) * a) * (1 - b) + (at(i, j + 1) * (1 - a) + at(i + 1, j + 1) * a) * b;
}
float round3(const std::vector<uint8_t>& t, float u, float v, float w) {
    u = (u - std::floor(u)) * kN - .5f; v = (v - std::floor(v)) * kN - .5f; w = (w - std::floor(w)) * kN - .5f; const int i = int(std::floor(u)), j = int(std::floor(v)), k = int(std::floor(w)); float r = 0;
    for (int z = 0; z < 2; ++z) for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x)
        r += t[((size_t(wrap(k + z, kN)) * kN + wrap(j + y, kN)) * kN + wrap(i + x, kN)) * 2] / 255.f * (x ? u - i : 1 - u + i) * (y ? v - j : 1 - v + j) * (z ? w - k : 1 - w + k);
    return r;
}
float left_of_sun(const float* p) {                       // p: metres, y up
    if (s.body.empty() || s.map8.empty()) return 1;
    const auto& C = s.c; const auto sat = [](float x) { return (std::min)(1.f, (std::max)(0.f, x)); }; const auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
    float d[3] = {C[3][0], (std::max)(C[3][1], .045f), C[3][2]}; const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); for (float& x : d) x /= l;
    const float base = C[1][2], high = C[1][3], closed = C[0][1], deck = C[22][3]; constexpr int n = 24; float tau = 0;
    for (int i = 0; i < n; ++i) {
        const float h = (i + .5f) / n, t = (base + (high - base) * h - p[1]) / d[1]; if (t < 0) continue;
        const float x = p[0] + d[0] * t, y = p[1] + d[1] * t, z = p[2] + d[2] * t, qx = x - C[1][0], qz = z - C[1][1];
        float m = round2(s.map8, qx / 47000, qz / 47000, 0) * .74f + round2(s.map8, qx / 171000 + .37f, qz / 171000 + .37f, 0) * .26f;
        if (deck > .01f) m = mix(m, m * .24f + round2(s.map8, qz / 15500 + .19f, qx / 15500 + .19f, 0) * .42f + round2(s.map8, qx / 5300 + .61f, qz / 5300 + .61f, 0) * .34f, deck);
        const float c = C[0][0] * 1.24f - .12f; float fx = ease(1 - c - mix(.22f, .15f, deck), 1 - c + mix(.30f, .20f, deck), mix(m, .5f + (m - .5f) * 1.45f, deck));
        float cell = 0; if (C[0][3] > .01f) cell = ease(1 - C[0][3] * .55f, 1.02f - C[0][3] * .35f, round2(s.map8, qx / 47000, qz / 47000, 2));
        fx = (std::max)(fx, cell); const float fy = (std::max)(mix(round2(s.map8, qx / 47000, qz / 47000, 1), .55f, closed), cell), fz = (std::max)(cell, C[0][2]);
        if (fx <= .004f) continue;
        const float top = mix(.24f, 1, mix(fy * fx, .8f, deck * .8f)), u = h / top; if (u >= 1) continue;
        float shape = std::pow(1 - u, mix(1.10f, .34f, closed)); if (deck > .01f) shape = mix(shape, sat(1 - (.50f * u * u + .12f * u) / (std::max)(fx, .05f)), deck);
        const float prof = ease(0, mix(.035f, .14f, closed), h) * shape * fx * mix(.86f, 1, (std::max)(closed, fz * .6f)); if (prof <= 0) continue;
        float a = round3(s.body, (qx + C[16][2] * h * 520) / 5400, (y - C[20][1] * .8f) / 4300, (qz + C[16][3] * h * 520) / 5400); a = mix(a, .60f + .40f * a, closed * .8f);
        tau += sat((a - 1 + prof) / (std::max)(prof, .24f) * 1.18f) * mix(.7f, 1.25f, h);
    }
    return std::exp(-tau * .072f * .55f * (high - base) / n / (std::max)(d[1], .12f));
}
// The card's state as it was, whatever is drawn in between.
struct Kept {
    int draw = 0, read = 0, vao = 0, was = 0, view[4] = {}, box[4] = {}; unsigned char mask[4] = {}; bool on[5] = {};
    static constexpr unsigned what[5] = {0x0C11 /*scissor*/, 0x0BE2 /*blend*/, 0x0B71 /*depth*/, 0x0B44 /*cull*/, 0x0B90 /*stencil*/};
    Kept() {
        gl.GetIntegerv(0x8CA6, &draw); gl.GetIntegerv(0x8CAA, &read); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x0BA2, view); gl.GetIntegerv(0x0C10, box); gl.GetBooleanv(0x0C23, mask);
        for (int i = 0; i < 5; ++i) { on[i] = gl.IsEnabled(what[i]) != 0; gl.Disable(what[i]); } gl.ColorMask(1, 1, 1, 1);
    }
    ~Kept() {
        for (int i = 0; i < 5; ++i) if (on[i]) gl.Enable(what[i]); gl.ColorMask(mask[0], mask[1], mask[2], mask[3]); gl.Scissor(box[0], box[1], box[2], box[3]); gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao)); gl.BindFramebuffer(0x8CA9, unsigned(draw)); gl.BindFramebuffer(0x8CA8, unsigned(read));
    }
};
void units(unsigned lut) { const unsigned t[4] = {s.noise, s.map, lut, s.shade}; for (unsigned i = 0; i < 4; ++i) { gl.BindSampler(105 + i, 0); gl.BindTextureUnit(105 + i, t[i]); } }
void shadows(int from, int to) {                         // of eight strips
    if (!from) { std::copy_n(s.c[0], 100, s.shadow[0]); s.shade_at[0] = s.drift[0]; s.shade_at[1] = s.drift[1]; gl.ProgramUniform4fv(s.p_shade, 0, 25, s.shadow[0]); }
    gl.NamedFramebufferTexture(s.fb, 0x8CE0, s.shade, 0); gl.BindFramebuffer(0x8D40, s.fb); gl.BindVertexArray(s.vao);
    gl.BindTextureUnit(108, 0); gl.Viewport(0, 0, kShade, kShade); gl.UseProgram(s.p_shade); gl.Enable(0x0C11); gl.Scissor(0, kShade / 8 * from, kShade, kShade / 8 * (to - from)); gl.DrawArrays(4, 0, 3); gl.Disable(0x0C11);
    if (to == 8) gl.GenerateTextureMipmap(s.shade); gl.BindTextureUnit(108, s.shade);
}
void beams(const Air& a, int from, int to) {              // of four parts
    if (s.set[6][0] + s.set[6][1] <= 0) return;           // set by moved(): none of them today
    float c[25][4]; std::copy_n(s.c[0], 100, c[0]); c[21][0] = s.set[3][0]; c[21][1] = s.set[3][1]; const int rows = kBeams[1] / 4; const float g[4] = {float(rows * from), s.set[7][0], s.set[7][1], 0};
    (void)a; gl.ProgramUniform4fv(s.p_beams, 0, 25, c[0]); gl.ProgramUniform4fv(s.p_beams, 30, 1, g); gl.UseProgram(s.p_beams); gl.BindImageTexture(7, s.beams, 0, 1, 0, 0x88B9, 0x822F);
    gl.DispatchCompute(unsigned(kBeams[0] / 8), unsigned(rows * (to - from) / 8), 1); gl.MemoryBarrier(0x8);
}
// From here on this one is as the clouds are at this moment.
float other(float a, float b) { return (std::max)(a, b) / (std::max)(1e-6f, (std::min)(a, b)); }        // how many times the one is the other
void begin(int layer, bool anew) {
    if (other(s.lit, s.lit_of[1 - layer]) > 1.10f) anew = true;                                            // what is remembered was painted in another light
    s.lit_of[layer] = s.lit;
    s.look = std::fmod(s.look + .61803399, 1.); auto& c = s.c; const int o = 1 - layer; c[23][2] = float(s.look); c[23][3] = anew ? 1.f : .30f;
    for (int i = 0; i < 3; ++i) c[24][i] = c[2][i] - s.drawn[o][i]; c[24][0] -= float(s.drift[0] - s.drift_of[o][0]); c[24][2] -= float(s.drift[1] - s.drift_of[o][1]);
    gl.BindSampler(109, 0); gl.BindTextureUnit(109, anew ? 0 : s.sky[o]);
    gl.ProgramUniform4fv(s.p_sky, 0, 25, s.c[0]); for (int i = 0; i < 3; ++i) s.drawn[layer][i] = s.c[2][i]; s.drift_of[layer][0] = s.drift[0]; s.drift_of[layer][1] = s.drift[1];
}
void strips(int layer, int from, int to) {
    gl.NamedFramebufferTexture(s.fb, 0x8CE0, s.sky[layer], 0); gl.BindFramebuffer(0x8D40, s.fb); gl.BindVertexArray(s.vao); gl.Viewport(0, 0, s.width, s.height); gl.UseProgram(s.p_sky);
    gl.Enable(0x0C11); for (int i = from; i < to; i += 8) { gl.Scissor(kStrip * i, 0, kStrip * (std::min)(8, to - i), s.height); gl.DrawArrays(4, 0, 3); } gl.Disable(0x0C11);
}
void moved(const Air& a, float blend) {
    s.set[0][0] = 1; s.set[0][1] = blend; s.set[0][2] = (std::max)(120.f, s.c[1][2] + .3f * (s.c[1][3] - s.c[1][2]) - a.eye[1]); { const float now_ = s.c[3][3] > .5f ? left_of_sun(a.eye) : 1.f; s.here += (now_ - s.here) * (s.any ? .06f : 1.f); s.set[0][3] = s.here; }
    for (int k = 0; k < 2; ++k) { s.set[1 + k][0] = a.eye[0] - s.drawn[k][0] - float(s.drift[0] - s.drift_of[k][0]); s.set[1 + k][1] = a.eye[1] - s.drawn[k][1]; s.set[1 + k][2] = a.eye[2] - s.drawn[k][2] - float(s.drift[1] - s.drift_of[k][1]); }
    s.set[3][0] = s.c[21][0] + float(s.drift[0] - s.shade_at[0]); s.set[3][1] = s.c[21][1] + float(s.drift[1] - s.shade_at[1]); s.set[3][2] = s.c[21][2]; s.set[3][3] = s.c[3][3] * (1 - .85f * a.dull);
    const float up = (std::max)(s.c[3][1], .045f); s.set[4][0] = s.c[3][0] / up; s.set[4][1] = s.c[3][2] / up; s.set[4][2] = s.c[1][2];
    // beams: only of the sun, and where there are both clouds and gaps
    const float cover = s.c[0][0], both = ease(.10f, .42f, cover) * (1 - ease(.80f, .97f, cover)) * (1 - ease(.05f, .75f, a.dull)) * s.c[3][3] * ease(.004f, .06f, s.c[3][1]);
    std::copy_n(s.c[3], 3, s.set[5]); s.set[5][3] = 0;
    for (int i = 0; i < 3; ++i) s.set[6][i] = a.low[2][i] * 1.5f * both; s.set[7][0] = 9.0e-5f * (std::min)(2.f, .6f + .4f * a.haze + .8f * a.wet); s.set[7][1] = 1500; s.set[7][2] = 1 + .85f * ease(.12f, .62f, cover) * (1 - .55f * a.dull) * s.c[3][3]; s.set[7][3] = s.c[3][3] * ease(.0f, .10f, s.c[3][1]) * (1 - .85f * a.dull);
}
void blow(const Air& a) {
    const double dt = s.was < 0 ? 0 : (std::min)(1., (std::max)(0., a.seconds - s.was)); s.was = a.seconds;
    const float n = (std::max)(.2f, std::hypot(a.from[0], a.from[1])), v = 4.5f + 21.f * a.wind; s.drift[0] -= a.from[0] / n * v * dt; s.drift[1] -= a.from[1] / n * v * dt;
}
}

bool open(Loader load, std::string& why) {
    if (s.ok || g_made.begun) return true;
    if (!gl.CreateTextures && !gl.load(load)) { why = "the card's functions are missing"; return false; }
    g_made.begun = true; std::thread(make).detach(); return true;
}
void close() {
    if (!s.ok) return;
    gl.DeleteTextures(1, &s.noise); gl.DeleteTextures(1, &s.map); gl.DeleteTextures(2, s.sky); gl.DeleteTextures(1, &s.shade); gl.DeleteTextures(1, &s.beams); gl.DeleteProgram(s.p_beams); gl.DeleteFramebuffers(1, &s.fb); gl.DeleteVertexArrays(1, &s.vao);
    gl.DeleteProgram(s.p_sky); gl.DeleteProgram(s.p_shade); const double x = s.drift[0], z = s.drift[1]; s = State(); s.drift[0] = x; s.drift[1] = z;
}
bool there() { return s.ok && s.any; }
float milliseconds() { return 0; }
bool whole(const Air& a, int looks) {
    if (!prepare(a.tier) || !a.lut) return false;
    s.lit = 1e-5f; for (int i = 0; i < 3; ++i) s.lit += a.amb[i] + .3f * (a.low[2][i] + a.moonc[i]);
    blow(a); reckon(a); Kept kept; units(a.lut); shadows(0, 8); for (int i = 0; i < looks; ++i) { begin(i & 1, !i); strips(i & 1, 0, s.strips); }
    const int last = (looks - 1) & 1; gl.GenerateTextureMipmap(s.sky[last]); s.any = true; s.fading = false; s.into = 1 - last; s.strip = 0; moved(a, last ? 1.f : 0.f); beams(a, 0, 4); return true;
}
void turn(const Air& a) {
    if (!prepare(a.tier) || !a.lut) { s.set[0][0] = 0; return; }
    const float key[6] = {a.hour, float(a.day), a.cover, a.dull, a.rain, a.fog};
    s.lit = 1e-5f; for (int i = 0; i < 3; ++i) s.lit += a.amb[i] + .3f * (a.low[2][i] + a.moonc[i]);
    const bool cut = !s.any || other(s.lit, s.lit_of[1 - s.into]) > 1.7f || std::fabs(key[0] - s.key[0]) > .05f || key[1] != s.key[1] || std::fabs(key[2] - s.key[2]) > .1f || std::fabs(key[3] - s.key[3]) > .1f || std::fabs(key[4] - s.key[4]) > .1f || std::fabs(key[5] - s.key[5]) > .1f;
    std::copy_n(key, 6, s.key); if (cut) { whole(a, 1); return; }
    blow(a); reckon(a);
    { Kept kept; units(a.lut); const int k = int(s.frame++ % 8); shadows(k, k + 1); beams(a, k & 3, (k & 3) + 1); }
    if (s.fading) {                                       // from the old one to the new one, as long as drawing one takes
        s.faded += 1. / s.strips; const float k = float((std::min)(1., s.faded)), b = s.into ? k : 1 - k; moved(a, b);
        if (k >= 1) { s.fading = false; s.into = 1 - s.into; s.strip = 0; }
        return;
    }
    { Kept kept; units(a.lut); gl.BindTextureUnit(109, s.sky[1 - s.into]); if (!s.strip) begin(s.into, false); strips(s.into, s.strip, s.strip + 1); if (++s.strip == s.strips) gl.GenerateTextureMipmap(s.sky[s.into]); }
    moved(a, s.into ? 0.f : 1.f); if (s.strip == s.strips) { s.fading = true; s.faded = 0; }
}
void none() { s.set[0][0] = 0; }
float here() { return s.ok && s.set[0][0] > .5f ? 1 - (1 - s.here) * s.set[3][3] : 1.f; }
void bind(unsigned program, bool with) {
    if (!program || !gl.GetUniformLocation) return;
    auto& at = s.places[program]; if (at.empty()) for (const char* n : {"uCloudSet[0]", "uCloudA", "uCloudB", "uCloudShade", "uCloudBeams"}) at.push_back(gl.GetUniformLocation(program, n));
    if (at[0] < 0) return;
    static const float bare[32] = {}; gl.ProgramUniform4fv(program, at[0], 8, with ? s.set[0] : bare); const int unit[4] = {kUnitA, kUnitB, kUnitShade, kUnitBeams}; for (int i = 0; i < 4; ++i) if (at[1 + i] >= 0) gl.ProgramUniform1i(program, at[1 + i], unit[i]);
    if (!s.ok) return; const unsigned t[4] = {s.sky[0], s.sky[1], s.shade, s.beams}; for (int i = 0; i < 4; ++i) { gl.BindSampler(unsigned(unit[i]), 0); gl.BindTextureUnit(unsigned(unit[i]), t[i]); }
}
}}
