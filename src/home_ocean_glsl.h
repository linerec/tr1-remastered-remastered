// The sea at Lara's Home (home_ocean.inl): its shaders. The waves are three FFT grids (ocean_spec.h's spectrum, run
// forward in time and turned into heights, sideways pulls and slopes on the GPU each frame); the surface is rings of
// polygons round the eye out past the horizon, each twice as coarse as the one inside it (a geometry clipmap), bent
// down with the earth's curve; the colour is the sky mirrored (the same air and clouds as the sky above: home_sky_glsl.h),
// the light through the water from the sea bed in the shallows, the sun's glitter as rough as the waves the pixel
// covers, the foam where the crests fold and along the shore.
#pragma once

namespace ocean_glsl {
// 1. The waves now: h(k, t) from the starting amplitudes (calm and storm blended by the weather), as the four complex
// fields the FFT turns into eight real ones (two at a time: a + ib).
const char* const kSpecCs = R"GLSL(#version 430 core
layout(local_size_x = 16, local_size_y = 16) in;
layout(rgba32f, binding = 0) uniform readonly image2DArray uOH0;
layout(rgba32f, binding = 1) uniform readonly image2DArray uOH1;
layout(rgba32f, binding = 2) uniform writeonly image2DArray uOPk0;
layout(rgba32f, binding = 3) uniform writeonly image2DArray uOPk1;
uniform vec4 uOT;   // x time (s, within the period), y the storm's share, z the speeds' step (rad/s), w n
uniform vec4 uOL;   // xyz the patches (m), w the choppiness
vec2 cmul(vec2 a, vec2 b) { return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }
vec2 ci(vec2 a) { return vec2(-a.y, a.x); }   // i a
void main() {
    ivec3 id = ivec3(gl_GlobalInvocationID);
    int n = int(uOT.w);
    float L = id.z == 0 ? uOL.x : (id.z == 1 ? uOL.y : uOL.z);
    vec2 k = 6.2831853 * vec2(id.x < n / 2 ? id.x : id.x - n, id.y < n / 2 ? id.y : id.y - n) / L;
    float kl = length(k);
    vec4 a = mix(imageLoad(uOH0, id), imageLoad(uOH1, id), uOT.y);
    float w = floor(sqrt(9.81 * kl) / uOT.z) * uOT.z;
    vec2 e = vec2(cos(w * uOT.x), sin(w * uOT.x));
    vec2 h = cmul(a.xy, e) + cmul(a.zw, vec2(e.x, -e.y));
    float ik = kl > 1e-6 ? 1.0 / kl : 0.0, c = uOL.w;
    vec2 dx = -ci(h) * k.x * ik * c, dz = -ci(h) * k.y * ik * c;        // the sideways pulls
    vec2 hx = ci(h) * k.x, hz = ci(h) * k.y;                            // the slopes
    vec2 dxx = h * k.x * k.x * ik * c, dzz = h * k.y * k.y * ik * c, dxz = h * k.x * k.y * ik * c;
    imageStore(uOPk0, id, vec4(dx + ci(h), dz + ci(dxx)));
    imageStore(uOPk1, id, vec4(hx + ci(hz), dzz + ci(dxz)));
}
)GLSL";

// 2. The inverse FFT along the rows (uODir 0) or the columns (1), in place: a work group a line, the line in shared
// memory, radix 2 (Cooley-Tukey from the bit-reversed order). OCEAN_N / OCEAN_HALF / OCEAN_LOGN are put in front.
const char* const kFftCs = R"GLSL(
layout(local_size_x = OCEAN_HALF) in;
layout(rgba32f, binding = 2) uniform image2DArray uOPk0;
layout(rgba32f, binding = 3) uniform image2DArray uOPk1;
uniform int uODir;
shared vec4 s0[OCEAN_N];
shared vec4 s1[OCEAN_N];
vec4 cm2(vec4 a, vec2 w) { return vec4(a.x * w.x - a.y * w.y, a.x * w.y + a.y * w.x, a.z * w.x - a.w * w.y, a.z * w.y + a.w * w.x); }
void main() {
    int t = int(gl_LocalInvocationID.x), line = int(gl_WorkGroupID.x), layer = int(gl_WorkGroupID.z);
    for (int r = 0; r < 2; ++r) {
        int i = t + r * (OCEAN_N / 2);
        ivec3 p = uODir == 0 ? ivec3(i, line, layer) : ivec3(line, i, layer);
        int j = int(bitfieldReverse(uint(i)) >> uint(32 - OCEAN_LOGN));
        s0[j] = imageLoad(uOPk0, p);
        s1[j] = imageLoad(uOPk1, p);
    }
    memoryBarrierShared();
    barrier();
    for (int s = 1; s <= OCEAN_LOGN; ++s) {
        int m = 1 << s, hm = m >> 1;
        int g = t / hm, j = t - g * hm;
        int i0 = g * m + j, i1 = i0 + hm;
        float a = 6.2831853 * float(j) / float(m);
        vec2 w = vec2(cos(a), sin(a));
        vec4 a0 = s0[i0], b0 = cm2(s0[i1], w), a1 = s1[i0], b1 = cm2(s1[i1], w);
        s0[i0] = a0 + b0; s0[i1] = a0 - b0;
        s1[i0] = a1 + b1; s1[i1] = a1 - b1;
        memoryBarrierShared();
        barrier();
    }
    for (int r = 0; r < 2; ++r) {
        int i = t + r * (OCEAN_N / 2);
        ivec3 p = uODir == 0 ? ivec3(i, line, layer) : ivec3(line, i, layer);
        imageStore(uOPk0, p, s0[i]);
        imageStore(uOPk1, p, s1[i]);
    }
}
)GLSL";

// 3. The fields as the drawing reads them: the pull and the height (m) with the foam in w (where the surface folds,
// the Jacobian under a threshold, kept and fading), and the slopes with the pulls' own derivatives (for the normal).
const char* const kOutCs = R"GLSL(#version 430 core
layout(local_size_x = 16, local_size_y = 16) in;
layout(rgba32f, binding = 2) uniform readonly image2DArray uOPk0;
layout(rgba32f, binding = 3) uniform readonly image2DArray uOPk1;
layout(rgba16f, binding = 4) uniform image2DArray uODispI;
layout(rgba16f, binding = 5) uniform writeonly image2DArray uODerI;
uniform vec4 uOF;   // x the foam's fading this frame, y the fold that starts foam, z its gain, w 1: no foam yet
void main() {
    ivec3 id = ivec3(gl_GlobalInvocationID);
    vec4 a = imageLoad(uOPk0, id), b = imageLoad(uOPk1, id);
    // a: Dx, height, Dz, dDx/dx; b: dh/dx, dh/dz, dDz/dz, dDx/dz
    float J = (1.0 + a.w) * (1.0 + b.z) - b.w * b.w;
    float was = uOF.w > 0.5 ? 0.0 : imageLoad(uODispI, id).w;
    float f = max(was * uOF.x, clamp((uOF.y - J) * uOF.z, 0.0, 1.0));
    imageStore(uODispI, id, vec4(a.x, a.y, a.z, f));
    imageStore(uODerI, id, vec4(b.x, b.y, a.w, b.z));
}
)GLSL";

// 4. The surface: a grid of n x n cells (its corners in aG), placed per ring (uOLev), the odd corners sliding onto the
// even ones toward the ring's outer edge (so it meets the coarser ring without cracks), the waves' pull and height read
// at a mip level that follows the distance (the same at a corner two rings share), the earth's curve.
const char* const kVs = R"GLSL(#version 430 core
layout(location = 0) in vec2 aG;
uniform vec4 uOV[4];      // the game's camera: rows: xyz an eye axis in the world, w the eye's place
uniform mat4 uOP;         // its projection
uniform vec4 uOLev;       // xy the ring's corner (world xz), z its cell (units), w its cells across
uniform vec4 uOCam;       // xyz the eye, w the sea's level (world y)
uniform vec4 uOGeo;       // x the curve (1 / 2R), y units a metre, z where the slide starts (0..1 of the ring), w lod scale
uniform vec4 uOCas[3];    // x 1 / the patch (units), y units a texel, z how shallow water calms it (0..1), w 0
uniform vec4 uOMaskO;     // xy the sea map's corner (world xz), zw 1 / its size
uniform vec4 uODbg;
uniform sampler2DArray uODisp;
uniform sampler2D uOMask;
out vec3 vW;
out vec2 vXZ;
out vec3 vM;              // x sea, y depth (m), z the height of the waves here (m)
out float vCalm;          // 1: calm water (the river), no surf
out float vDh;            // the distance to the eye
float rk_shallow(float depth, float k) { return mix(1.0, 0.18 + 0.82 * smoothstep(0.4, 7.0, depth), k); }
void main() {
    float n = uOLev.w, c = uOLev.z;
    vec2 p = uOLev.xy + aG * c;
    vec2 mid = uOLev.xy + vec2(0.5 * n * c);
    float r = max(abs(p.x - mid.x), abs(p.y - mid.y)) / (0.5 * n * c);
    float m = smoothstep(uOGeo.z, 1.0, r);
    p -= mod(aG, 2.0) * c * m;
    vec3 mk = texture(uOMask, (p - uOMaskO.xy) * uOMaskO.zw).rgb;
    vCalm = mk.z;
    float depth = mk.y * 32.0;
    float dist = length(p - uOCam.xz);
    vec3 D = vec3(0.0);
    for (int i = 0; i < 3; ++i) {
        float lod = log2(max(dist * uOGeo.w / uOCas[i].y, 1.0));
        D += textureLod(uODisp, vec3(p * uOCas[i].x, float(i)), lod).xyz * rk_shallow(depth, uOCas[i].z);
    }
    if (int(uODbg.x + 0.5) == 6) D = vec3(0.0);
    vec3 W = vec3(p.x + D.x * uOGeo.y, uOCam.w - D.y * uOGeo.y + dist * dist * uOGeo.x, p.y + D.z * uOGeo.y);
    // where the floor lies just under the water, the troughs stay over it (or it showed through them, dark patches)
    W.y = min(W.y, uOCam.w + depth * uOGeo.y - 40.0);
    vW = W;
    vXZ = p;
    vM = vec3(mk.x, depth, D.y);
    vec3 q = W - uOCam.xyz;
    gl_Position = uOP * vec4(dot(uOV[0].xyz, q), dot(uOV[1].xyz, q), dot(uOV[2].xyz, q), 1.0);
    vDh = length(q);
}
)GLSL";

// 4b. Before it, what lies under the old sea's level out from the eye is pushed to the back of the depth buffer: the
// level's floors and planes made for the old flat sea lie just under its level, and the waves' troughs went below them
// (dark patches the game's fog had made black). The sea then covers all of it; the light through the water still sees
// it in the scene's copy. Near the eye it stays, the shallows' sand and Lara in the water meeting the waves as they
// are. A triangle over the screen; colour untouched (blended zero, one), depth written always.
const char* const kSinkVs = R"GLSL(#version 430 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";
const char* const kSinkFs = R"GLSL(#version 430 core
uniform sampler2D uOSceneDep;
uniform sampler2D uOMask;
uniform mat4 uOIP;
uniform vec4 uOV[4];       // the game's camera: rows: xyz an eye axis in the world, w the eye's place
uniform vec4 uOScene;      // xy the scene copy's viewport corner, zw its size
uniform vec4 uOMaskO;      // xy the sea map's corner (world xz), zw 1 / its size
uniform vec4 uOSink;       // x the sea's level (world y), y from how far (units), z how far under the level (units),
                          // w the old water's dark body under the level (units: sunk at any distance)
uniform vec4 uODry;
out vec4 fragColor;
void main() {
    ivec2 at = ivec2(gl_FragCoord.xy - uOScene.xy);
    float d = texelFetch(uOSceneDep, at, 0).r;
    if (d >= 0.9999999) discard;
    vec2 uv = (vec2(at) + 0.5) / uOScene.zw;
    vec4 v = uOIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    vec3 q = v.xyz / v.w;
    vec3 w = vec3(uOV[0].w, uOV[1].w, uOV[2].w) + q.x * uOV[0].xyz + q.y * uOV[1].xyz + q.z * uOV[2].xyz;
    bool body = abs(w.y - (uOSink.x + uOSink.w)) < 12.0;
    if (w.y < uOSink.x + uOSink.z || (length(q) < uOSink.y && !body)) discard;
    if (w.x > uODry.x && w.z > uODry.y && w.x < uODry.z && w.z < uODry.w) discard;
    if (texture(uOMask, (w.xz - uOMaskO.xy) * uOMaskO.zw).r < 0.5) discard;   // (no sea drawn there)
    fragColor = vec4(0.0);
    gl_FragDepth = 1.0;
}
)GLSL";

// 5. Its colour (after home_sky_glsl.h's air and clouds, rk_dec / rk_enc).
const char* const kFs = R"GLSL(
in vec3 vW;
in vec2 vXZ;
in vec3 vM;
in float vCalm;
in float vDh;
uniform vec4 uOCam;
uniform vec4 uOGeo;
uniform vec4 uOCas[3];
uniform vec4 uOVar[6];     // per cascade, two: the slope variance a read at mip 1..8 has averaged away
uniform vec4 uOShade;      // x the ripples' slope variance (finer than the grids), y the foam's gain, z the far sea's
                           // haze stretch, w 1: write sRGB (the framebuffer does not convert)
uniform vec4 uOHaze;       // x the fog distance, y its falloff power, z the drawn world's reach, w the shore foam
uniform vec4 uOFog;        // rgb the haze's colour as the shaders put it in
uniform vec4 uOScene;      // xy the scene copy's viewport corner, zw its size
uniform mat4 uOIP;         // the camera's projection inverted
uniform vec4 uODbg;        // x a test view ([weather] ocean_debug): 1 flat red, 2 the light through, 3 the mirror, 4 the
                           // normal, 5 the sea map and depth
uniform sampler2D uOSceneCol;
uniform sampler2D uOSceneDep;
uniform sampler2DArray uODisp;
uniform sampler2DArray uODer;
out vec4 fragColor;
float rk_shallow(float depth, float k) { return mix(1.0, 0.18 + 0.82 * smoothstep(0.4, 7.0, depth), k); }
float rk_ovar(int c, float lod) {
    float l = clamp(lod, 0.0, 8.0);
    int i = int(floor(l));
    float f = l - float(i);
    float a = i == 0 ? 0.0 : uOVar[c * 2 + (i - 1) / 4][(i - 1) & 3];
    float b = uOVar[c * 2 + min(i, 7) / 4][min(i, 7) & 3];
    return mix(a, b, f);
}
float rk_scene_dist(vec2 uv) {
    float d = textureLod(uOSceneDep, uv, 0.0).r;
    if (d >= 0.9999999) return 1e12;
    vec4 v = uOIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return length(v.xyz / v.w);
}
// the sky in the mirror: the air and its clouds as the sky above has them, under cloud the deck
vec3 rk_ocean_sky(vec3 r) {
    vec3 c = rk_atmo(r);
    c = mix(c, ATM_CLOUD.rgb * rk_cloud_ratio(r), rk_atm_photo(r).a * 0.6 * (1.0 - ATM_ON.z));
    float n;
    c = mix(c, rk_deck(r, n) * 0.9, ATM_ON.z);
    return c + rk_atm_stars(r) * 0.6;
}
// a light's glitter: the facets of a surface whose slopes (round the normal n) have the mean square m2
vec3 rk_ocean_spec(vec3 ray, vec3 n, vec3 l, vec3 lc, float m2) {
    if (l.y > 0.02) return vec3(0.0);
    vec3 v = -ray, h = normalize(l + v);
    float nh = max(dot(n, h), 1e-3), nh2 = nh * nh;
    float D = exp(-(1.0 - nh2) / (nh2 * m2)) / (3.14159265 * m2 * nh2 * nh2);
    float F = 0.02 + 0.98 * pow(1.0 - clamp(dot(h, v), 0.0, 1.0), 5.0);
    float nl = dot(n, l);
    return lc * (F * D / (4.0 * max(dot(n, v), 0.05))) * smoothstep(-0.05, 0.1, nl);
}
float rk_ofbm(vec2 p) { return rk_anoise(p) * 0.55 + rk_anoise(p * 2.13 + 7.1) * 0.3 + rk_anoise(p * 4.7 + 3.3) * 0.15; }
uniform vec4 uODry;        // world x0 z0 x1 z1: a hull keeps the sea out of there
void main() {
    if (vM.x < 0.5 || (vW.x > uODry.x && vW.z > uODry.y && vW.x < uODry.z && vW.z < uODry.w)) discard;
    vec3 cam = uOCam.xyz;
    vec3 v = vW - cam;
    float d = length(v);
    vec3 ray = v / d;
    // the slopes and the foam of the three grids (mipmapped, anisotropic: far away they average, and what they lose
    // goes to the roughness: Bruneton's way)
    vec4 der = vec4(0.0);
    float foam = 0.0, var = uOShade.x;
    for (int i = 0; i < 3; ++i) {
        vec3 uv = vec3(vXZ * uOCas[i].x, float(i));
        float sh = rk_shallow(vM.y, uOCas[i].z);
        der += texture(uODer, uv) * sh;
        foam += texture(uODisp, uv).w * (i == 0 ? 1.0 : 0.6);
        vec2 fx = dFdx(uv.xy), fy = dFdy(uv.xy);
        float lod = log2(max(max(length(fx), length(fy)) * uOCas[i].w, 1e-6));
        var += rk_ovar(i, lod) * sh * sh;
    }
    vec2 sl = vec2(der.x / max(1.0 + der.z, 0.2), der.y / max(1.0 + der.w, 0.2));
    vec3 n = normalize(vec3(-sl.x, -1.0, -sl.y));
    if (!gl_FrontFacing) n = -n;
    vec3 V = -ray;
    float nv = clamp(dot(n, V), 1e-3, 1.0);
    // the far sea: rough at the grazing look, its glitter wide
    float F = 0.02 + 0.98 * pow(1.0 - nv, 5.0) / (1.0 + 6.0 * var);
    vec3 r = reflect(ray, n);
    r = normalize(vec3(r.x, min(r.y, -0.004), r.z));
    float dim = smoothstep(0.0, 0.22, ATM_PHASE.w);   // in fog the mirror shows fog, and nothing is seen through the water
    vec3 sky = mix(rk_ocean_sky(r), ATM_FOG.rgb, dim);
    // the water itself: its own colour (the light it scatters back) and, where it is shallow, the sea bed through it
    vec3 body = (ATM_AMB.rgb + ATM_SUNC.rgb * 0.15 * max(0.0, -ATM_SUN.y) + ATM_MOONC.rgb * 0.05) * vec3(0.030, 0.078, 0.096);
    vec2 suv = (gl_FragCoord.xy - uOScene.xy) / uOScene.zw;
    vec2 ruv = suv + vec2(n.x, n.z) * 0.035 * (1.0 - smoothstep(4000.0, 30000.0, d));
    float bd = rk_scene_dist(ruv);
    if (bd < d) { ruv = suv; bd = rk_scene_dist(suv); }
    float bed_d = rk_scene_dist(suv);
    float thick = max(bd - d, 0.0) / uOGeo.y;                          // metres of water along the look
    float below = bed_d > 1e11 ? 99.0 : max(ray.y * (bed_d - d), 0.0) / uOGeo.y;   // and straight down
    vec3 refr = body;
    // (the floor as the world drew it, its fog taken out again: far off the game's own fog had made it black)
    float seen = bd < 1e11 ? exp(-pow(bd / uOHaze.x, uOHaze.y)) : 0.0;
    if (seen > 0.2) {
        vec3 T = exp(-thick * vec3(0.46, 0.075, 0.055));
        vec3 bed = max(rk_dec(textureLod(uOSceneCol, ruv, 0.0).rgb) - uOFog.rgb * (1.0 - seen), vec3(0.0)) / seen;
        refr = mix(body, bed * T + body * (1.0 - T), smoothstep(0.2, 0.6, seen) * (1.0 - dim));
    }
    vec3 col = sky * F + refr * (1.0 - F);
    // the sun's and the moon's glitter, as rough as the waves this pixel covers
    float m2 = max(var, 2.5e-3);
    col += rk_ocean_spec(ray, n, ATM_SUN.xyz, ATM_SUNC.rgb, m2) * ATM_SUN.w;
    col += rk_ocean_spec(ray, n, ATM_MOON.xyz, ATM_MOONC.rgb, m2) * ATM_MOON.w;
    // the light through the crests, looking toward a low sun
    vec3 sh = normalize(vec3(ATM_SUN.x, 0.0, ATM_SUN.z) + 1e-5);
    float back = pow(max(dot(ray, sh), 0.0), 4.0) * smoothstep(-0.1, 1.2, vM.z) * (1.0 - F);
    col += ATM_SUNC.rgb * vec3(0.08, 0.30, 0.26) * 0.06 * back * ATM_SUN.w * smoothstep(0.0, 0.08, -ATM_SUN.y + 0.02);
    // foam: where the waves fold (the grids' own, fading behind the crests) and along the shore, in broken patches
    float pat = rk_ofbm(vXZ / 900.0 + uOCam.w * 0.0 + ATM_SUNC.w * vec2(0.02, -0.015));
    float shore = uOHaze.w * (1.0 - smoothstep(0.05, 0.9, below)) * (1.0 - smoothstep(0.0, 1.2, vM.y)) * (1.0 - vCalm);
    float wave = 0.5 + 0.5 * sin(ATM_SUNC.w * 0.9 - below * 4.0 + pat * 6.0);
    float f = clamp(foam * uOShade.y * smoothstep(0.25, 0.7, pat + foam * 0.3) + shore * (0.4 + 0.6 * wave) * smoothstep(0.2, 0.6, pat), 0.0, 1.0);
    f *= 1.0 - smoothstep(20000.0, 120000.0, d) * 0.7;
    vec3 lit = ATM_AMB.rgb * 2.2 + ATM_SUNC.rgb * max(0.0, -ATM_SUN.y) * 0.9 + ATM_MOONC.rgb * max(0.0, -ATM_MOON.y) * 0.3;
    col = mix(col, lit * 0.72, f);
    // the haze, as the world's shaders put it in (the finish then makes it the air's colour): the same distance as
    // theirs up to the drawn world's reach, thinner over the open sea beyond
    float dh = vDh;   // (the distance the finish will read from the depth: its haze and this one the same)
    float tau = pow(min(dh, uOHaze.z) / uOHaze.x, uOHaze.y) + max(dh - uOHaze.z, 0.0) / (uOHaze.x * uOShade.z);
    float av = exp(-tau);
    col = col * av + uOFog.rgb * (1.0 - av);
    int dbg = int(uODbg.x + 0.5);
    if (dbg == 1) col = vec3(1.0, 0.0, 0.0);
    else if (dbg == 2) col = refr;
    else if (dbg == 3) col = sky * F;
    else if (dbg == 4) col = n * vec3(0.5, -0.5, 0.5) + 0.5;
    else if (dbg == 5) col = vec3(vM.x, vM.y / 32.0, f);
    else if (dbg == 6) col = vec3(0.0, 1.0, 0.0);
    else if (dbg == 7) col = rk_dec(textureLod(uOSceneCol, suv, 0.0).rgb) * 4.0;
    else if (dbg == 8) col = vec3(clamp((bed_d - d) / 2000.0, 0.0, 1.0), bed_d < d ? 1.0 : 0.0, bed_d > 1e11 ? 1.0 : 0.0);
    col = max(col, vec3(0.0));
    fragColor = vec4(uOShade.w > 0.5 ? rk_enc(col) : col, 1.0);
}
)GLSL";

// 6. In the picture's finish (rock.cpp kPostFix, after home_sky_glsl.h): where the sea is drawn, its haze (the same as
// the shader's above) and the air's colour toward the horizon.
const char* const kFix = R"GLSL(
uniform vec4 uOcean;   // x 1 the sea is drawn, y its level (world y), z the drawn world's reach, w the far haze's stretch
float rk_ocean_a(float d, float fog, float s) {
    return exp(-(pow(min(d, uOcean.z) / fog, s) + max(d - uOcean.z, 0.0) / (fog * uOcean.w)));
}
vec3 rk_ocean_air(vec3 ray) {
    vec3 dd = normalize(vec3(ray.x, -0.025, ray.z));
    float n;
    vec3 c = mix(rk_atmo(dd), rk_deck(dd, n) * 0.85, ATM_ON.z * 0.9);
    return mix(mix(c, rk_atm_photo(dd).rgb, ATM_ON.y), ATM_FOG.rgb, smoothstep(0.0, 0.22, ATM_PHASE.w));
}
)GLSL";
}   // namespace ocean_glsl
