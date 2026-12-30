// See airborne.h.
#include "airborne.h"
#include "wind_law.h"
#include "air_law.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char* fmt, ...); namespace airborne {
bool on = true, rest = false; float amount = 1; int force[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
namespace {
constexpr float kM = 434.f;
constexpr int kUnits = 120;                              // 120..126: depth, from above, places, ground, unrest, leaves, veils

// Metres, y up, from the town's corner. A: [0] eye, seconds; [1] the wind's way (xz), how hard, m/s; [2] the box: wide, high, kind, how much;
// [3..5] how far three paces of it have drifted (mod box), w their fall; [6] toward the sun, y up, w how much of it here; [7] its light; [8] the sky's light, w night;
// [9] from above: middle (m), one over its width, whether it is there; [10] the picture: size, a pixel at one metre, day; [11] rain, snow, lying, wet; [12] air_law, by the metre;
// [13] the lamps: burn, are they there; [14] moon's or sun's side for the glow; [15] veils: snow drift, falling, rain, dust; [16] the eye's height over the ground, -, -, encoded
const char* const kHead = R"GLSL(#version 450 core
layout(binding = 120) uniform sampler2D uDep;
layout(binding = 121) uniform sampler2D uOver;
layout(binding = 122) uniform sampler2D uPlace;
layout(binding = 123) uniform sampler2D uLand;
layout(binding = 124) uniform sampler2D uUnrest;
layout(location = 0) uniform vec4 A[17];
layout(location = 17) uniform vec4 uRow[3];
layout(location = 20) uniform mat4 uProj;
const float TOWN = 1024. * 1024. / 434.;
vec3 enc(vec3 l) { return mix(l * 12.92, 1.055 * pow(max(l, vec3(1e-6)), vec3(1. / 2.4)) - .055, step(vec3(.0031308), l)); }
float seen_at(ivec2 p) { float z = texelFetch(uDep, p, 0).r; return z >= .9999999 ? 1e6 : abs(uProj[3][2] / (uProj[2][2] + z * 2. - 1.)) / 434.; }
vec4 place(vec2 p) { vec2 q = p / TOWN; return any(greaterThan(abs(q - .5), vec2(.499))) ? vec4(0.) : textureLod(uPlace, q, 0.); }
float land(vec2 p) { vec2 q = p / TOWN; return any(greaterThan(abs(q - .5), vec2(.499))) ? -5.9 : textureLod(uLand, q, 0.).r; }
// what lies uppermost here: roof, bridge or the ground itself; far below everything where nobody knows
float top(vec2 p) {
    if (A[9].w < .5) return -999.;
    vec2 q = (p - A[9].xy) * A[9].z + .5;
    return any(greaterThan(abs(q - .5), vec2(.49))) ? -999. : (.5 - textureLod(uOver, q, 0.).r) * 184.332;
}
)GLSL" WIND_LAW R"GLSL(
float left_of(float way, float high) { return exp(-way / (1. + high / 45.) * A[12].x - A[12].z * (1. - exp(-way / (1. + high / 45.) * A[12].y))); }
)GLSL";

const char* const kFlyVs = R"GLSL(
struct Lamp { vec4 at, light; };
layout(std430, binding = 18) readonly buffer Lamps { vec4 lamp[]; };
layout(std430, binding = 19) readonly buffer Lit { uint lit[]; };
out vec3 v_uv; flat out vec4 v_col; flat out vec4 v_way;    // rgb, how much of it; kind, how far, picture, light through it
vec3 pick(uint n) { uvec3 q = uvec3(n, n * 1664525u + 1013904223u, n * 22695477u + 1u); q ^= q >> 16; q *= 0x7feb352du; q ^= q >> 15; q *= 0x846ca68bu; q ^= q >> 16; return vec3(q) / 4294967295.; }
mat3 turn(vec3 a, float t) { float c = cos(t), s = sin(t); vec3 k = a * (1. - c); return mat3(k.x * a + vec3(c, s * a.z, -s * a.y), k.y * a + vec3(-s * a.z, c, s * a.x), k.z * a + vec3(s * a.y, -s * a.x, c)); }
vec3 burning(vec3 p) {
    if (A[13].y < .5 || A[13].x <= .05) return vec3(0.);
    vec3 c = p * 434., sum = vec3(0.); ivec2 g = ivec2(c.xz / 8192.); if (any(lessThan(g, ivec2(0))) || any(greaterThan(g, ivec2(127)))) return sum;
    int at = (g.x * 128 + g.y) * 24, n = int(lit[at]);
    for (int i = 1; i <= n && i < 24; ++i) {
        uint id = lit[at + i]; vec4 a = lamp[2u * id], l = lamp[2u * id + 1u]; if (l.a <= 0.) continue;
        vec3 d = a.xyz - c; float r = dot(d, d), k = max(0., 1. - r / (a.w * a.w)); sum += (l.r > l.b * 1.35 ? mix(l.rgb, vec3(1., .55, .19), .5) : l.rgb) * k * k * l.a / (1. + r / 2.25e6);
    }
    return sum * A[13].x;
}
void main() {
    int kind = int(A[2].z); uint id = uint(gl_InstanceID); vec3 h = pick(id * 3u + 17u), g = pick(id * 3u + 18u), k = pick(id * 3u + 19u);
    gl_Position = vec4(2., 2., 2., 1.); v_uv = vec3(0.); v_col = vec4(0.); v_way = vec4(0.);
    vec3 eye = A[0].xyz, box = vec3(A[2].x, A[2].y, A[2].x); float now = A[0].w, hard = A[1].z; vec2 way = A[1].xy;
    vec4 pace = A[3 + int(id % 3u)];
    vec3 mid = eye + vec3(0., box.y * (kind == 0 || kind == 8 ? .18 : .22), 0.);
    vec3 p = mid + mod(h * box + pace.xyz - mid, box) - .5 * box;
    vec3 e_ = abs(p - mid) / (.5 * box); float edge = 1. - smoothstep(.80, 1., max(e_.x, e_.z));
    float blow = gust(p.xz, way, hard, now), soft = clamp(hard * 1.4, .12, 1.);
    // the unrest of the air: whirls of ten metres and of two, that travel with it
    vec2 q = (p.xz - way * A[1].w * now * .55);
    vec4 w1 = textureLod(uUnrest, q / 41. + p.y * .013, 0.) - .5, w2 = textureLod(uUnrest, q.yx / 9.7 - p.y * .05 + .37, 0.) - .5;
    float loose = kind == 1 ? 1.5 : kind == 2 ? 1.3 : kind == 3 ? 1.6 : kind == 0 ? .8 : kind == 8 ? .12 : 1.;
    vec3 swirl = (w1.xyz * vec3(5., 2.6, 5.) + w2.xyz * vec3(1.8, 1.1, 1.8)) * loose * (.30 + .9 * blow) * soft + vec3(way.x, 0., way.y) * (blow - .4) * 2.4 * hard * loose;
    p += swirl;
    vec4 here = place(p.xz); float ground = land(p.xz), up = top(p.xz), size = .01, much = 1., gone = 1.; vec3 tone = vec3(.93), n = vec3(0., 1., 0.); float art = -1., through = 0.;
    bool lies = false;
    if (kind == 0) {                                       // flakes: in clumps when it is mild and still, small and hard in a gale
        float sheet = textureLod(uUnrest, (p.xz - way * A[1].w * now * .8) / 173., 0.).r; much = A[2].w * mix(1., .25 + 1.5 * smoothstep(.32, .68, sheet), .35 + .45 * soft);
        size = mix(.0165, .0062, min(hard * 1.4, 1.)) * (.55 + 1.1 * g.y * g.y);
    } else if (kind == 1 || kind == 2) {                   // leaves, petals: from the crowns the wind comes over
        int c = kind - 1; float reach = 6. + 34. * hard, from_ = 0.;
        for (int i = 0; i < 4; ++i) { float f = float(i) / 3.; from_ = max(from_, place(p.xz - way * reach * f * f)[c] * (1. - .62 * f)); }
        much = A[2].w * from_ * (.16 + 1.9 * blow * blow * (.25 + 1.2 * hard) + .34 * hard) * (kind == 2 ? 3.6 : 1.);
        size = kind == 1 ? .056 * (.62 + .75 * g.y) : .0215 * (.65 + .7 * g.y);
        float floor_ = up > ground - 1.5 && up < ground + 1.4 ? up : ground;
        if (p.y < floor_ + .03) {                          // down: it runs along the ground, hops, lies a while
            if (p.y < floor_ - (1.2 + 2.2 * blow * hard)) return;
            lies = true; float hop = abs(sin(now * (3. + 5. * g.z) + 40. * h.x)); p.y = floor_ + .02 + hop * hop * (.05 + .30 * blow * hard) * g.x;
        }
        art = floor(k.x * 15.999);
        if (kind == 1) { float late = smoothstep(285., 325., A[10].w); art = floor(mix(k.x, k.x * k.x * .5 + .22, late * .5) * 15.999); }
        else art = 16. + floor(k.x * 12.999);
        float spin = (kind == 1 ? 2.6 : 3.8) + 6. * g.z * (.3 + blow * hard); vec3 axis = normalize(vec3(k.y - .5, .25 * (k.z - .5), g.z - .5) + 1e-4);
        mat3 r = lies ? turn(vec3(0., 1., 0.), 6.28 * h.y + p.x * 1.7) * turn(vec3(1., 0., 0.), (p.y - floor_) * 7. * (g.y - .3)) : turn(axis, now * spin + 6.2831 * h.x) * turn(vec3(0., 1., 0.), 6.2831 * k.z + now * (g.x - .5) * 2.);
        if (!lies) { float t = now * (1.9 + 1.7 * g.x) + 6.28 * h.z; p += vec3(sin(t), .35 * cos(2. * t), cos(t * .83)) * (kind == 1 ? .16 : .09) * (1. - .5 * soft); }
        n = r[1]; vec2 s = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; float shown = smoothstep(g.x, g.x + .10, much);
        if (up > p.y + .25 && up > ground + 1.9) return;                                         // under a roof there is no wind
        float d = length(p - eye); size *= shown * edge * smoothstep(.25, .7, d); if (size <= .0004) return;
        float px = A[10].z * d, grown = max(size, .85 * px); v_col.a = min(1., size * size / (grown * grown) * 1.3);
        vec3 c3 = p + (r[0] * s.x + r[2] * s.y) * grown; vec3 rel = (c3 - eye) * vec3(434., -434., 434.);
        vec3 l = normalize(A[6].xyz + 1e-5), v = normalize(eye - p); float nl = dot(n, l), nv = dot(n, v);
        // among crowns the sun comes through in flecks: a leaf flares up in one and goes out again
        float roof_ = smoothstep(.25, .85, here.r) * (1. - smoothstep(9., 17., p.y - ground)), fleck = smoothstep(.50, .72, textureLod(uUnrest, (p.xz - A[6].xz / max(A[6].y, .15) * p.y) / 23., 0.).b);
        float shade_ = A[6].w * mix(1., .10 + .90 * fleck, roof_ * (kind == 1 ? 1. : .5)), under_ = 1. - .52 * roof_;
        bool front = nl * nv > 0.; through = front ? 0. : 1.;
        vec3 light = A[7].rgb * shade_ * abs(nl) * .3183 * (front ? 1. : kind == 1 ? .62 : .8) + A[8].rgb * (.72 + .28 * abs(n.y)) * (lies ? .8 : 1.) * under_ + burning(p) * .55;
        v_col.rgb = light; v_col.a *= left_of(d, max(p.y + eye.y + 11.8, 0.) * .5); v_way = vec4(float(kind), d, art, through); v_uv = vec3(s * .5 + .5, 0.);
        gl_Position = uProj * vec4(dot(uRow[0].xyz, rel), dot(uRow[1].xyz, rel), dot(uRow[2].xyz, rel), 1.);
        return;
    } else if (kind == 3) {                                // thistledown, poplar's wool: rises over warm grass
        much = A[2].w * (.12 + .9 * max(here.a, .6 * here.r)) * (.5 + .5 * textureLod(uUnrest, p.xz / 90., 0.).g); size = .010 * (.6 + .8 * g.y); p.y += 1.2 * w1.y;
    } else if (kind == 4) {                                // gnats dancing in clouds over grass and water
        vec3 c = floor(p / vec3(5.5, 3.5, 5.5)); vec3 m = (c + .3 + .4 * pick(uint(int(c.x) * 73 + int(c.z) * 179 + int(c.y) * 31))) * vec3(5.5, 3.5, 5.5);
        p = m + (h - .5) * vec3(1.5, 1.3, 1.5) + .16 * vec3(sin(now * (5. + 4. * g.x) + 50. * h.y), sin(now * (7. + 5. * g.y) + 50. * h.z), cos(now * (6. + 4. * g.z) + 50. * h.x));
        here = place(m.xz); ground = land(p.xz); if (m.y - ground > 4.2) return; much = A[2].w * here.a * step(.62, fract(m.x * .37 + m.z * .61)); size = .0032;
    } else if (kind == 5) {                                // powder off the lying snow
        float hh = h.y * h.y * h.y; p.y = max(ground, up < ground + 1.4 ? up : ground) + .03 + hh * (1.2 + 2.6 * blow * hard); much = A[2].w * (blow * 1.5 - .15) * (.65 + 1.2 * here.b); size = .0052 * (.6 + .8 * g.y);
    } else if (kind == 8) {                                // rain
        float sheet = textureLod(uUnrest, (p.xz - way * A[1].w * now * .9) / 121., 0.).r; much = A[2].w * mix(1., .35 + 1.3 * smoothstep(.3, .7, sheet), soft); size = .0016;
    }
    if (up > p.y + .10 && up > -900.) return;
    if (p.y < ground - .05) return;
    float shown = smoothstep(g.x - .02, g.x + .06, much); if (shown <= 0.) return;
    vec3 d3 = p - eye; float d = length(d3), px = A[10].z * d;
    float fade = shown * edge * smoothstep(kind == 8 ? .5 : .35, kind == 8 ? 1.6 : 1.3, d) * left_of(d, max(p.y + eye.y + 11.8, 0.) * .5);
    // how it is smeared in the time of one picture
    vec3 speed = vec3(way.x * A[1].w * (.7 + .8 * blow), -pace.w, way.y * A[1].w * (.7 + .8 * blow)) * (kind == 8 ? 1. / 34. : kind == 4 ? 0. : kind == 0 ? 1. / 190. : 1. / 70.);
    vec3 rel = d3 * vec3(434., -434., 434.), s3 = speed * vec3(434., -434., 434.);
    vec3 at = vec3(dot(uRow[0].xyz, rel), dot(uRow[1].xyz, rel), dot(uRow[2].xyz, rel)), go = vec3(dot(uRow[0].xyz, s3), dot(uRow[1].xyz, s3), dot(uRow[2].xyz, s3));
    if (at.z > -40.) return;
    float grown = max(size, .72 * px); vec2 along = go.xy - at.xy * (go.z / at.z); float len = length(along) * .5; vec2 u = len > 1. ? along / (2. * len) : vec2(1., 0.);
    vec2 s = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; float half_ = grown * 434. + len;
    at.xy += u * s.x * half_ + vec2(-u.y, u.x) * s.y * grown * 434.;
    float thin = size * size / (grown * grown) * (kind == 8 ? grown / size : 1.);
    float smear = kind == 8 ? 1. : (grown * 434. / half_) * .55 + .45;
    vec3 l = normalize(A[14].xyz + 1e-5); float c = dot(normalize(d3), l), glow = pow(max(c, 0.), 6.);
    vec3 sun = A[7].rgb * A[6].w, sky = A[8].rgb * (1. + 1.1 * A[8].w), night = burning(p);
    vec3 col = kind == 4 ? sun * (.05 + 1.1 * glow) + sky * .06 : kind == 3 ? sun * (.20 + 1.5 * glow) + sky * .95 : kind == 8 ? sun * (.03 + .5 * glow) + sky * .85 + night * 1.2 : sun * (.24 + .60 * glow) + sky * .98 + night * 2.4;
    v_col = vec4(col, fade * min(1., thin * 1.6) * smear * (kind == 8 ? .52 : kind == 3 ? .8 : kind == 4 ? .9 : .92));
    v_way = vec4(float(kind), d, -1., half_ / (grown * 434.)); v_uv = vec3(s, 0.);
    gl_Position = uProj * vec4(at, 1.);
}
)GLSL";
const char* const kFlyFs = R"GLSL(
layout(binding = 125) uniform sampler2DArray uArt;
in vec3 v_uv; flat in vec4 v_col; flat in vec4 v_way;
layout(location = 0, index = 0) out vec4 o; layout(location = 0, index = 1) out vec4 hide;
void main() {
    float far_ = seen_at(ivec2(gl_FragCoord.xy)), z = 1. / (gl_FragCoord.w * 434.), a = v_col.a; vec3 c = v_col.rgb;
    if (z > far_ + .05) discard;
    if (v_way.z >= 0.) {
        vec4 t = texture(uArt, vec3(v_uv.xy, v_way.z)); a *= smoothstep(.30, .62, t.a); vec3 k = t.rgb;
        if (v_way.w > .5) k = pow(k, vec3(1.18)) * vec3(1.22, 1.06, .66);      // the light through it: veins dark, the rest aglow
        c *= k * (v_way.x == 1. ? vec3(.86, .84, .84) : vec3(1.));
    } else {
        float r = v_way.w; vec2 q = vec2(max(abs(v_uv.x) * r - (r - 1.), 0.), v_uv.y); float e = dot(q, q);
        a *= v_way.x == 8. ? (1. - e) * (.35 + .65 * (1. - abs(v_uv.x))) : exp(-2.6 * e) * (1. - smoothstep(.7, 1., e));
        a *= clamp((far_ - z) * 6. + .3, 0., 1.);
    }
    if (a <= .003) discard;
    c = c / (1. + max(max(c.r, max(c.g, c.b)) - 1., 0.)); c = A[16].w > .5 ? enc(c) : c;
    o = vec4(c * a, (A[16].w > .5 ? dot(c, vec3(.299, .587, .114)) : 1.) * a); hide = vec4(a);
}
)GLSL";

// What is too fine and too much for single flakes: snow running over the ground in ribbons, smoking off ridges, the curtains of a shower. Walked through at half the size.
const char* const kVeilFs = R"GLSL(
layout(location = 0) out vec4 o;
float smoke(vec3 p, float t) {
    vec2 way = A[1].xy, side = vec2(-way.y, way.x); vec2 q = vec2(dot(p.xz, way) - t, dot(p.xz, side));
    q.y += 2.2 * sin(q.x * .06) + .9 * sin(q.x * .21 + q.y * .1);
    float a = textureLod(uUnrest, vec2(q.x / 46., q.y / 9.5), 0.).r, b = textureLod(uUnrest, vec2(q.x / 15. + .3, q.y / 3.6 + p.y * .2), 0.).g;
    return smoothstep(.42, .80, a * .62 + b * .44);
}
void main() {
    vec2 size = A[10].xy * .5, ndc = gl_FragCoord.xy / size * 2. - 1.; ivec2 full = ivec2(gl_FragCoord.xy * 2.);
    vec3 v = vec3((ndc.x + uProj[2][0]) / uProj[0][0], (ndc.y + uProj[2][1]) / uProj[1][1], -1.);
    vec3 lv = uRow[0].xyz * v.x + uRow[1].xyz * v.y + uRow[2].xyz * v.z; float stretch = length(lv); vec3 d = vec3(lv.x, -lv.y, lv.z) / stretch, eye = A[0].xyz;
    float seen = min(seen_at(clamp(full, ivec2(0), ivec2(A[10].xy) - 1)) * stretch, 900.), now = A[0].w, hard = A[1].z, run = A[1].w * now;
    const float start[16] = float[16](0., 8., 2., 10., 12., 4., 14., 6., 3., 11., 1., 9., 15., 7., 13., 5.); ivec2 cell = ivec2(gl_FragCoord.xy) & 3;
    float grain = (start[cell.x + 4 * cell.y] + .5) / 16., tau = 0., last = 0.; const int N = 20;
    for (int i = 0; i < N; ++i) {
        float f = (float(i) + grain) / float(N), t = 1.2 + 899. * f * f * f, ds; if (t > seen) { ds = seen - last; t = mix(last, seen, .5); if (ds <= 0.) break; } else { ds = t - last; }
        last = min(1.2 + 899. * f * f * f, seen); vec3 p = eye + d * t; vec4 here = place(p.xz); float g = land(p.xz), h = p.y - g, up = top(p.xz), k = 0.;
        float blow = gust(p.xz, A[1].xy, hard, now);
        if (A[15].x > 0. && h > -1.5) {
            float skin = max(p.y - max(g, up < g + 1.5 ? up : g), 0.), low = exp(-skin / (.20 + 1.3 * blow * hard)) * (.10 + 1.15 * blow) * smoke(p, run * 1.15) * .55;
            // off a ridge the wind goes on where the ground does not
            float plume = 0.; for (int j = 1; j < 4; ++j) { float back = float(j * j) * 7.; vec2 q = p.xz - A[1].xy * back; float r = place(q).b, y = p.y - land(q); plume = max(plume, r * r * exp(-abs(y - back * .05) / (1.0 + back * .11)) * (1. - float(j) * .2)); }
            k += A[15].x * (low * step(up, p.y + .3) + plume * .050 * smoothstep(5., 40., t) * (.25 + 1.2 * blow) * (.35 + smoke(p * vec3(.6, .3, .6), run * .9)));
        }
        if (A[15].y + A[15].z > 0. && h > -3.) {
            vec2 q = (p.xz - A[1].xy * run * .85 + A[1].xy * (p.y * .5 * (hard + .1))); float a = textureLod(uUnrest, q / 190., 0.).r, b = textureLod(uUnrest, vec2(q.x + p.y * .7, q.y * .8 + p.y * 1.5) / 83., 0.).g;
            float sheet = smoothstep(.30, .80, a * .55 + b * .47); k += (A[15].y * .0075 + A[15].z * .0048) * (.18 + 1.9 * sheet * (.4 + .6 * min(hard, 1.)));
        }
        if (A[15].w > 0. && h > -1.) k += A[15].w * .0012 * exp(-max(h, 0.) / 7.) * (.4 + here.a + here.r);
        if (up > p.y + .3) k *= .15;
        tau += k * ds; if (last >= seen || tau > 5.) break;
    }
    o = vec4(1. - exp(-tau), seen, 0., 0.);
    if (A[15].w > 8.) { vec3 p = eye + d * seen; float g = land(p.xz), up = top(p.xz); o.r = A[15].w < 9.05 ? smoke(p, run) : A[15].w < 9.15 ? gust(p.xz, A[1].xy, hard, now) : A[15].w < 9.25 ? clamp((p.y - g) * .25 + .5, 0., 1.) : clamp((p.y - up) * .25 + .5, 0., 1.); }
}
)GLSL";
const char* const kLayFs = R"GLSL(
layout(binding = 126) uniform sampler2D uVeil;             // how much of it stands before a point, and how far that point is
layout(location = 0, index = 0) out vec4 o; layout(location = 0, index = 1) out vec4 hide;
void main() {
    vec2 at = gl_FragCoord.xy * .5 - .5; ivec2 b = ivec2(floor(at)) - 1, lim = textureSize(uVeil, 0) - 1; float here = min(seen_at(ivec2(gl_FragCoord.xy)), 900.), w = 0., s = 0.;
    for (int i = 0; i < 16; ++i) {                         // sixteen neighbours walked with sixteen different starts: together one smooth walk, of those that look at the same thing
        vec2 v = texelFetch(uVeil, clamp(b + ivec2(i & 3, i >> 2), ivec2(0), lim), 0).rg; float k = 1. / (.03 + abs(v.g - here) / (here + 1.)); s += v.r * k; w += k;
    }
    s /= w; if (s < .002) discard;
    vec2 ndc = gl_FragCoord.xy / A[10].xy * 2. - 1.; vec3 v = vec3((ndc.x + uProj[2][0]) / uProj[0][0], (ndc.y + uProj[2][1]) / uProj[1][1], -1.);
    vec3 d = normalize(uRow[0].xyz * v.x + uRow[1].xyz * v.y + uRow[2].xyz * v.z); d.y = -d.y; float c0 = dot(d, normalize(A[14].xyz + 1e-5));
    vec3 c = A[7].rgb * A[6].w * vec3(.15, .165, .185) * (1. + 3. * pow(max(c0, 0.), 5.)) + A[8].rgb * 1.02;
    c = c / (1. + max(max(c.r, max(c.g, c.b)) - 1., 0.)); c = A[16].w > .5 ? enc(c) : c;
    float grain = (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))) - .5) / 255.;
    o = vec4(c * s + grain, (A[16].w > .5 ? dot(c, vec3(.299, .587, .114)) : 1.) * s); hide = vec4(s);
}
)GLSL";
const char* const kFullVs = R"GLSL(#version 450 core
void main() { gl_Position = vec4(vec2(gl_VertexID & 1, gl_VertexID >> 1) * 4. - 1., 0., 1.); }
)GLSL";

struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage2D, unsigned, int, unsigned, int, int) F(void, TextureStorage3D, unsigned, int, unsigned, int, int, int)
    F(void, TextureSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void*) F(void, TextureSubImage3D, unsigned, int, int, int, int, int, int, int, unsigned, unsigned, const void*)
    F(void, TextureParameteri, unsigned, unsigned, int) F(void, GenerateTextureMipmap, unsigned) F(void, DeleteTextures, int, const unsigned*) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned)
    F(void, CreateFramebuffers, int, unsigned*) F(void, NamedFramebufferTexture, unsigned, unsigned, unsigned, int) F(void, DeleteFramebuffers, int, const unsigned*) F(void, BindFramebuffer, unsigned, unsigned)
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, DrawArraysInstanced, unsigned, int, int, int)
    F(void, Viewport, int, int, int, int) F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, PixelStorei, unsigned, int)
    F(void, GetIntegerv, unsigned, int*) F(void, GetBooleanv, unsigned, unsigned char*) F(void, ColorMask, unsigned char, unsigned char, unsigned char, unsigned char) F(void, DepthMask, unsigned char)
    F(void, BlendFuncSeparate, unsigned, unsigned, unsigned, unsigned) F(void, BindBufferBase, unsigned, unsigned, unsigned)
    F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*)
    F(void, GetShaderInfoLog, unsigned, int, int*, char*) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*)
    F(void, GetProgramInfoLog, unsigned, int, int*, char*) F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned)
    F(void, ProgramUniform4fv, unsigned, int, int, const float*) F(void, ProgramUniformMatrix4fv, unsigned, int, int, unsigned char, const float*)
#undef F
    bool load(Loader l) {
        bool all = true;
        const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) { log("airborne: no %s", n); all = false; } };
#define G(n) get(n, "gl" #n);
        G(CreateTextures) G(TextureStorage2D) G(TextureStorage3D) G(TextureSubImage2D) G(TextureSubImage3D) G(TextureParameteri) G(GenerateTextureMipmap) G(DeleteTextures) G(BindTextureUnit) G(BindSampler)
        G(CreateFramebuffers) G(NamedFramebufferTexture) G(DeleteFramebuffers) G(BindFramebuffer) G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(DrawArraysInstanced)
        G(Viewport) G(Enable) G(Disable) G(IsEnabled) G(PixelStorei) G(GetIntegerv) G(GetBooleanv) G(ColorMask) G(DepthMask) G(BlendFuncSeparate) G(BindBufferBase)
        G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog) G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader)
        G(DeleteProgram) G(UseProgram) G(ProgramUniform4fv) G(ProgramUniformMatrix4fv)
#undef G
        return all;
    }
} gl;

struct State {
    bool ok = false; unsigned fly = 0, veil = 0, lay = 0, vao = 0, fb = 0, places = 0, land = 0, unrest = 0, art = 0, half = 0; int hw = 0, hh = 0;
    double drift[3][2] = {}, fell[3] = {}, last = -1; std::vector<uint8_t> place; std::vector<uint16_t> ground; int n = 0;
} s;

unsigned program(const char* name, std::vector<const char*> vs, std::vector<const char*> fs) {
    const auto one = [&](unsigned kind, const std::vector<const char*>& t) {
        const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, int(t.size()), t.data(), nullptr); gl.CompileShader(q);
        int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("airborne: %s does not compile: %s", name, l); } return q;
    };
    const unsigned v = one(0x8B31, vs), f = one(0x8B30, fs), p = gl.CreateProgram(); gl.AttachShader(p, v); gl.AttachShader(p, f); gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("airborne: %s does not link: %s", name, l); }
    gl.DeleteShader(v); gl.DeleteShader(f); if (!ok) { gl.DeleteProgram(p); return 0; } return p;
}
void sampling(unsigned t, bool mips, bool round) {
    gl.TextureParameteri(t, 0x2801, mips ? 0x2703 : 0x2601); gl.TextureParameteri(t, 0x2800, 0x2601); for (unsigned w : {0x2802u, 0x2803u}) gl.TextureParameteri(t, w, round ? 0x2901 : 0x812F);
}
uint32_t mixed(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
// four fields of soft lumps that come round again after 256
std::vector<uint8_t> unrest() {
    constexpr int N = 256; std::vector<float> f(size_t(N) * N * 4); std::vector<uint8_t> o(f.size());
    for (int c = 0; c < 4; ++c) {
        float a = 1; for (int cells = 8, k = 0; k < 4; ++k, cells *= 2, a *= .5f) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
            const float u = float(x) * cells / N, v = float(y) * cells / N; const int i = int(u), j = int(v); float p = u - i, q = v - j; p = p * p * (3 - 2 * p); q = q * q * (3 - 2 * q);
            const auto at = [&](int s_, int t) { return mixed(mixed(uint32_t((s_ % cells) + 1000 * k + 91 * c)) + uint32_t(t % cells) * 57u) / 4294967296.f; };
            f[(size_t(y) * N + x) * 4 + c] += a * ((at(i, j) * (1 - p) + at(i + 1, j) * p) * (1 - q) + (at(i, j + 1) * (1 - p) + at(i + 1, j + 1) * p) * q);
        }
        float lo = 9, hi = -9; for (size_t i = c; i < f.size(); i += 4) { lo = (std::min)(lo, f[i]); hi = (std::max)(hi, f[i]); }
        for (size_t i = c; i < f.size(); i += 4) o[i] = uint8_t(255 * (f[i] - lo) / (hi - lo));
    }
    return o;
}
float ease(float a, float b, float x) { x = (std::min)(1.f, (std::max)(0.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }

struct Flight { int kind; float much; struct { float wide, high; int n; } box[3]; };
struct Mood { Flight f[5]; int n = 0; float veil[4] = {}; };
Mood mood(const View& v) {
    Mood m; const float w = v.wind; const auto told = [&](int k, float x) { return (force[k] >= 0 ? force[k] / 100.f : x) * amount; };
    const auto add = [&](int kind, float much, Flight f) { much = told(kind, much); if (much > .01f) { f.kind = kind; f.much = much; m.f[m.n++] = f; } };
    const float d = float(v.day), dry = 1 - (std::min)(1.f, v.rain * 3 + v.snow * 4), up = std::asin((std::max)(-1.f, (std::min)(1.f, -v.sun[1]))) * 57.3f, warm = ease(110, 150, d) * (1 - ease(245, 275, d));
    add(0, v.snow > .01f ? .25f + .75f * v.snow : 0, {0, 0, {{8, 6, 8000}, {30, 18, 30000}, {96, 44, 46000}}});
    add(8, v.rain > .01f ? .22f + .78f * v.rain : 0, {0, 0, {{9, 7, 4200}, {30, 20, 14000}, {88, 40, 20000}}});
    add(1, ease(258, 288, d) * (1 - ease(318, 348, d)) * (1 - .55f * (std::min)(1.f, v.rain * 1.5f)) * (1 - .8f * v.lying), {0, 0, {{15, 9, 4200}, {46, 20, 20000}, {140, 34, 40000}}});
    add(2, ease(91, 104, d) * (1 - ease(134, 152, d)) * (1 - .4f * v.rain), {0, 0, {{11, 8, 8000}, {32, 16, 32000}, {90, 26, 50000}}});
    if (m.n < 4) add(3, ease(126, 146, d) * (1 - ease(182, 200, d)) * dry * (1 - ease(.5f, .9f, w)) * ease(2, 9, up) * .5f, {0, 0, {{14, 8, 260}, {48, 18, 900}, {0, 0, 0}}});
    if (m.n < 4) add(4, warm * dry * (1 - ease(.30f, .55f, w)) * ease(-1, 3, up) * (1 - ease(14, 26, up)), {0, 0, {{22, 6, 2600}, {60, 7, 9000}, {0, 0, 0}}});
    if (m.n < 5) add(5, v.lying * ease(.34f, .8f, w) * (1 - ease(.2f, .7f, v.rain)), {0, 0, {{16, 1, 4000}, {60, 1, 16000}, {0, 0, 0}}});
    m.veil[0] = told(6, v.lying * ease(.36f, .95f, w) * (1 - ease(.1f, .5f, v.rain))); m.veil[1] = v.snow * amount * (.35f + .8f * (std::min)(1.f, w)); m.veil[2] = v.rain * amount * (.25f + .75f * (std::min)(1.f, w));
    m.veil[3] = told(7, 0);
    return m;
}
struct Kept {
    int draw = 0, read = 0, vao = 0, was = 0, view[4] = {}, blend[4] = {}; unsigned char mask[4] = {}, deep = 0; bool on[5] = {};
    static constexpr unsigned what[5] = {0x0C11, 0x0BE2, 0x0B71, 0x0B44, 0x0B90};         // scissor, blend, depth, cull, stencil
    Kept() {
        gl.GetIntegerv(0x8CA6, &draw); gl.GetIntegerv(0x8CAA, &read); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x0BA2, view); gl.GetBooleanv(0x0C23, mask); gl.GetBooleanv(0x0B72, &deep);
        gl.GetIntegerv(0x80C9, &blend[0]); gl.GetIntegerv(0x80C8, &blend[1]); gl.GetIntegerv(0x80CB, &blend[2]); gl.GetIntegerv(0x80CA, &blend[3]);
        for (int i = 0; i < 5; ++i) { on[i] = gl.IsEnabled(what[i]) != 0; gl.Disable(what[i]); } gl.ColorMask(1, 1, 1, 1); gl.DepthMask(0);
    }
    ~Kept() {
        for (int i = 0; i < 5; ++i) if (on[i]) gl.Enable(what[i]); else gl.Disable(what[i]); gl.ColorMask(mask[0], mask[1], mask[2], mask[3]); gl.DepthMask(deep); gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.BlendFuncSeparate(unsigned(blend[0]), unsigned(blend[1]), unsigned(blend[2]), unsigned(blend[3])); gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao));
        gl.BindFramebuffer(0x8CA9, unsigned(draw)); gl.BindFramebuffer(0x8CA8, unsigned(read));
    }
};
}

bool open(Loader load, const std::wstring& folder, std::string& why) {
    if (s.ok) return true;
    if (!gl.CreateTextures && !gl.load(load)) { why = "the card's functions are missing"; return false; }
    const auto file = [&](const char* name, std::vector<uint8_t>& to) {
        FILE* f = nullptr;
#ifdef _WIN32
        if (_wfopen_s(&f, (folder + L"/" + std::wstring(name, name + std::strlen(name))).c_str(), L"rb")) f = nullptr;
#else
        f = fopen((std::string(folder.begin(), folder.end()) + "/" + name).c_str(), "rb");
#endif
        if (!f) return false; fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET); to.resize(size_t((std::max)(0L, n))); const bool all = fread(to.data(), 1, to.size(), f) == to.size(); fclose(f); return all;
    };
    std::vector<uint8_t> map, art; uint32_t h[2] = {};
    if (!file("air.map", map) || map.size() < 16 || memcmp(map.data(), "KMSAIR01", 8)) { why = "air.map is missing"; return false; }
    memcpy(h, map.data() + 8, 8); if (h[0] < 64 || h[0] > 4096 || map.size() != 16 + size_t(h[0]) * h[0] * 6) { why = "air.map is broken"; return false; }
    if (!file("leaves.art", art) || art.size() < 16 || memcmp(art.data(), "KMSLEAF1", 8)) { why = "leaves.art is missing"; return false; }
    uint32_t a[2]; memcpy(a, art.data() + 8, 8); if (a[0] < 16 || a[0] > 1024 || a[1] < 29 || a[1] > 64 || art.size() != 16 + size_t(a[0]) * a[0] * 4 * a[1]) { why = "leaves.art is broken"; return false; }
    s.fly = program("what flies", {kHead, kFlyVs}, {kHead, kFlyFs}); s.veil = program("the veils", {kFullVs}, {kHead, kVeilFs}); s.lay = program("their laying on", {kFullVs}, {kHead, kLayFs});
    if (!s.fly || !s.veil || !s.lay) { why = "a program does not compile"; return false; }
    gl.CreateVertexArrays(1, &s.vao); gl.CreateFramebuffers(1, &s.fb); int align = 4; gl.GetIntegerv(0x0CF5, &align); gl.PixelStorei(0x0CF5, 1);
    const int n = int(h[0]); s.n = n;
    gl.CreateTextures(0x0DE1, 1, &s.places); gl.TextureStorage2D(s.places, 1, 0x8058, n, n); gl.TextureSubImage2D(s.places, 0, 0, 0, n, n, 0x1908, 0x1401, map.data() + 16); sampling(s.places, false, false);
    gl.CreateTextures(0x0DE1, 1, &s.land); gl.TextureStorage2D(s.land, 1, 0x822D, n, n); gl.TextureSubImage2D(s.land, 0, 0, 0, n, n, 0x1903, 0x140B, map.data() + 16 + size_t(n) * n * 4); sampling(s.land, false, false);
    const auto u = unrest(); gl.CreateTextures(0x0DE1, 1, &s.unrest); gl.TextureStorage2D(s.unrest, 1, 0x8058, 256, 256); gl.TextureSubImage2D(s.unrest, 0, 0, 0, 256, 256, 0x1908, 0x1401, u.data()); sampling(s.unrest, false, true);
    int levels = 1; while ((int(a[0]) >> levels) > 3) ++levels;
    gl.CreateTextures(0x8C1A, 1, &s.art); gl.TextureStorage3D(s.art, levels, 0x8C43, int(a[0]), int(a[0]), int(a[1])); gl.TextureSubImage3D(s.art, 0, 0, 0, 0, int(a[0]), int(a[0]), int(a[1]), 0x1908, 0x1401, art.data() + 16);
    gl.GenerateTextureMipmap(s.art); sampling(s.art, true, false); gl.PixelStorei(0x0CF5, align);
    return s.ok = true;
}
void close() {
    if (!s.ok) return;
    for (unsigned t : {s.places, s.land, s.unrest, s.art, s.half}) if (t) gl.DeleteTextures(1, &t);
    for (unsigned p : {s.fly, s.veil, s.lay}) gl.DeleteProgram(p); gl.DeleteFramebuffers(1, &s.fb); gl.DeleteVertexArrays(1, &s.vao); s = State();
}
bool there() { return s.ok && on && !rest && amount > 0; }
bool wanted(const View& v) { if (!on || amount <= 0) return false; const Mood m = mood(v); return m.n || m.veil[0] + m.veil[1] + m.veil[2] + m.veil[3] > .01f; }

void paint(const View& v) {
    if (!s.ok || !v.rows || !v.proj || v.w < 8 || v.h < 8 || !wanted(v)) return;
    const Mood m = mood(v); const float len = (std::max)(.2f, std::hypot(v.from[0], v.from[1])), way[2] = {-v.from[0] / len, -v.from[1] / len}, speed = .8f + 12.5f * v.wind;
    const double dt = s.last < 0 ? 0 : (std::min)(.25, (std::max)(0., v.seconds - s.last)); s.last = v.seconds;
    static const float pace[3] = {.80f, 1.f, 1.22f}; for (int i = 0; i < 3; ++i) { for (int k = 0; k < 2; ++k) s.drift[i][k] = std::fmod(s.drift[i][k] + way[k] * speed * pace[i] * dt, 1e6); }
    const float eye[3] = {float((v.rows[3] - v.corner[0]) / kM), float((v.corner[1] - v.rows[7]) / kM), float((v.rows[11] - v.corner[2]) / kM)};
    float A[17][4] = {}; const auto put = [&](int i, float x, float y, float z, float w) { A[i][0] = x; A[i][1] = y; A[i][2] = z; A[i][3] = w; };
    put(0, eye[0], eye[1], eye[2], float(std::fmod(v.seconds, 3600.))); put(1, way[0], way[1], v.wind, speed);
    const bool sun = -v.sun[1] > -.02f; const float* l = sun ? v.sun : v.moon; const float up = (std::max)(0.f, -l[1]);
    const float shut = ease(.02f, .30f, v.rain + v.snow); put(6, l[0], -l[1], l[2], (sun ? v.open : 1) * (1 - shut)); if (sun) put(7, v.sun_c[0], v.sun_c[1], v.sun_c[2], 0); else put(7, v.moonc[0] * .22f, v.moonc[1] * .24f, v.moonc[2] * .30f, 0);
    if (!sun && up <= 0) put(7, 0, 0, 0, 0);
    float sky[3]; std::copy_n(v.amb, 3, sky);                       // under a closed sky all light is the cloud's: pale, from everywhere
    { const float l0 = .2126f * sky[0] + .7152f * sky[1] + .0722f * sky[2], l1 = l0 + (sun ? .16f * up * (.2126f * v.sun_c[0] + .7152f * v.sun_c[1] + .0722f * v.sun_c[2]) : 0.f); const float grey[3] = {.975f * l1, .995f * l1, 1.02f * l1}; for (int i = 0; i < 3; ++i) sky[i] += (grey[i] - sky[i]) * shut; }
    put(8, (std::max)(sky[0], (.062f + .075f * v.lying) * v.night), (std::max)(sky[1], (.078f + .078f * v.lying) * v.night), (std::max)(sky[2], (.118f + .082f * v.lying) * v.night), v.night); put(9, float((v.over_at[0] - v.corner[0]) / kM), float((v.over_at[1] - v.corner[2]) / kM), v.over_at[2] * kM, v.over ? 1.f : 0.f);
    put(10, float(v.w), float(v.h), 2.f / (std::fabs(v.proj[5]) * v.h), float(v.day)); put(11, v.rain, v.snow, v.lying, v.wet); put(12, v.thin[0] * kM, v.thin[1] * kM, v.thin[2], 0);
    put(13, v.burn, v.lamps && v.lit ? 1.f : 0.f, 0, 0); put(14, l[0], -l[1], l[2], 0); put(15, m.veil[0], m.veil[1], m.veil[2], m.veil[3]); put(16, 0, 0, 0, v.encoded ? 1.f : 0.f);
    float rows[3][4]; for (int i = 0; i < 12; ++i) rows[i / 4][i % 4] = v.rows[i];
    Kept kept; gl.BindVertexArray(s.vao);
    const unsigned t[6] = {v.depth, v.over, s.places, s.land, s.unrest, s.art}; for (unsigned i = 0; i < 6; ++i) { gl.BindSampler(kUnits + i, 0); gl.BindTextureUnit(kUnits + i, t[i]); }
    if (v.lamps && v.lit) { gl.BindBufferBase(0x90D2, 18, v.lamps); gl.BindBufferBase(0x90D2, 19, v.lit); }
    const auto tell = [&](unsigned p) { gl.ProgramUniform4fv(p, 0, 17, A[0]); gl.ProgramUniform4fv(p, 17, 3, rows[0]); gl.ProgramUniformMatrix4fv(p, 20, 1, 0, v.proj); gl.UseProgram(p); };
    if (m.veil[0] + m.veil[1] + m.veil[2] + m.veil[3] > .01f) {
        const int hw = (v.w + 1) / 2, hh = (v.h + 1) / 2;
        if (!s.half || s.hw != hw || s.hh != hh) { if (s.half) gl.DeleteTextures(1, &s.half); gl.CreateTextures(0x0DE1, 1, &s.half); gl.TextureStorage2D(s.half, 1, 0x822F, hw, hh); sampling(s.half, false, false); s.hw = hw; s.hh = hh; }
        gl.NamedFramebufferTexture(s.fb, 0x8CE0, s.half, 0); gl.BindFramebuffer(0x8CA9, s.fb); gl.Viewport(0, 0, hw, hh); tell(s.veil); gl.DrawArraysInstanced(4, 0, 3, 1);
        gl.BindFramebuffer(0x8CA9, unsigned(kept.draw)); gl.Viewport(0, 0, v.w, v.h); gl.BindSampler(126, 0); gl.BindTextureUnit(126, s.half);
        gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 0x88FA, 1, 0x88FA); tell(s.lay); gl.DrawArraysInstanced(4, 0, 3, 1);      // one minus the second colour
    }
    gl.Viewport(0, 0, v.w, v.h); gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 0x88FA, 1, 0x88FA);
    static const float falls[9][3] = {{.75f, 1.05f, 1.5f}, {.8f, 1.15f, 1.6f}, {.55f, .8f, 1.1f}, {.05f, .14f, .25f}, {0, 0, 0}, {.1f, .2f, .3f}, {}, {}, {6.6f, 7.8f, 9.f}};
    const int q = v.tier >= 3 ? 8 : v.tier == 2 ? 6 : 4;
    for (int i = 0; i < m.n; ++i) for (const auto& b : m.f[i].box) {
        const Flight& f = m.f[i]; if (b.n <= 0) continue; const bool still = f.kind == 4;
        for (int k = 0; k < 3; ++k) put(3 + k, still ? 0 : float(std::fmod(s.drift[k][0], b.wide)), float(std::fmod(-falls[f.kind][k] * v.seconds, b.high)), still ? 0 : float(std::fmod(s.drift[k][1], b.wide)), falls[f.kind][k]);
        put(2, b.wide, b.high, float(f.kind), f.much); tell(s.fly); gl.DrawArraysInstanced(5, 0, 4, b.n * q / 8);
    }
}
}}
