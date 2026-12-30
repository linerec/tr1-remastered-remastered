// The sea at Lara's Home (home_ocean.inl): its shaders. The waves are three FFT grids (ocean_spec.h's spectrum, run
// forward in time and turned into heights, sideways pulls and slopes on the GPU each frame); the surface is rings of
// polygons round the eye out past the horizon, each twice as coarse as the one inside it (a geometry clipmap), bent
// down with the earth's curve; the colour is the sky mirrored (the same air and clouds as the sky above: home_sky_glsl.h),
// the light through the water from the sea bed in the shallows, the sun's glitter as rough as the waves the pixel
// covers, the foam where the crests fold and along the shore.
#pragma once
#include "murk_law.h"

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
out float vShare;         // how much of the water is the sea's: none in the harbour's basins, all of it outside their mouths (basin_sea.inl)
out float vDh;            // the distance to the eye
#ifdef LENS_PROBE
layout(std430,binding=49) buffer Felt { int felt[4]; };        // how high it stands at the lens, and at most a step and a half round it (murk.h)
#endif
layout(location=96) uniform vec4 uCoast[3];
layout(location=115) uniform vec4 uWhale[8];       // the great whale (whale.h): snout over the sea, its light under water; tail; ring: middle, how far, how strong; the water it stirs; the way it lay, since when, fallen; three lights
)GLSL"
#include "city_shore.inl"
#include "swash_read.inl"
R"GLSL(
out vec3 vN;              // the surf's own normal (y up), nothing elsewhere
out float vThick;         // metres of water the light has come through in a crest
float rk_shallow(float depth, float k) { return mix(1.0, 0.18 + 0.82 * smoothstep(0.4, 7.0, depth), k); }
// the surf's net: rows a cell apart for 96 cells to either side of the eye, then two, then six
float surf_row(int r) { int k = abs(r - 298), o = k <= 96 ? k : k <= 198 ? 96 + 2 * (k - 96) : 300 + 6 * (k - 198); return uSurf[1].z + float(r < 298 ? -o : o); }
void main() {
#ifdef SURF_MESH
    vec2 at_ = vec2(float(gl_VertexID % 784) + .5, clamp(surf_row(gl_VertexID / 784) + .5, 0., SURF_N.y)) * SURF_DX + vec2(SURF_WEST, 0.);
    vec2 p = at_ * 434. - vec2(184320., -499712.);
#else
    float n = uOLev.w, c = uOLev.z;
    vec2 p = uOLev.xy + aG * c;
    vec2 mid = uOLev.xy + vec2(0.5 * n * c);
    float r = max(abs(p.x - mid.x), abs(p.y - mid.y)) / (0.5 * n * c);
    float m = smoothstep(uOGeo.z, 1.0, r);
    p -= mod(aG, 2.0) * c * m;
#endif
    vec4 mk = texture(uOMask, (p - uOMaskO.xy) * uOMaskO.zw);
    vShare = mk.w;
    vCalm = mk.z;
    float depth = mk.y * 32.0;
    float dist = length(p - uOCam.xz);
    vec2 metres = (p+vec2(184320.,-499712.))/434.;
    vec4 coast = oceanBank(metres,uCoast[0].z);
    float bank = smoothstep(.04,.7,abs(coast.z));
    float quiet = max(mk.z,metres.y>=0. && metres.y<1208. ?
        (1.-bank)*(1.-smoothstep(1.,15.,abs(coast.x))) : 0.);
    vCalm = quiet;
    float tide_=uCoast[0].y*tideShare(metres.y);
    coast.y+=tide_; depth=max(.03,depth+tide_);
    depth = mix(depth,max(.03,coast.y),bank);
    vec3 D = vec3(0.0);
    for (int i = 0; i < 3; ++i) {
        float lod = log2(max(dist * uOGeo.w / uOCas[i].y, 1.0));
        D += textureLod(uODisp, vec3(p * uOCas[i].x, float(i)), lod).xyz * rk_shallow(depth, uOCas[i].z);
    }
    D *= 1.-.86*quiet;
    if (bank>.001) {
        vec4 wave = shoreWave(metres,coast,uCoast[0].x);
        D *= 1.-.86*bank*(1.-smoothstep(.08,1.25,coast.y));
        D.y += shoreLift(wave,metres.y<-600. ? coveTide(uCoast[0].w) : 0.);
    }
    D.y+=tide_;
    // behind the strip that is reckoned the ebb has left the flats: their own hollows hold what stands there
    if (uSurf[0].x>.5 && metres.x<SURF_WEST+.6 && metres.y>-2. && metres.y<247. && uStand.y>.5) D=vec3(0.,tide_-.6,0.);
    vN = vec3(0.); vThick = 0.;
    vec2 uv=swashUV(metres);
    float weight=uSurf[0].x>.5 ? surfShare(metres) : swashSkin(uv,uCoast[0].z).w;
    if (uSurf[0].x>.5 && metres.y>-60. && metres.y<320. && metres.x>SURF_WEST) {
        // the swell on its way in: out of the open sea, and into the grid that works out how it breaks
        float off_=metres.x-surfEnd(clamp(metres.y,0.,245.)), in_=smoothstep(170.,20.,off_)*smoothstep(-60.,0.,metres.y)*smoothstep(320.,245.,metres.y);
        if (off_>-9.5) D.y+=swellAt(metres.y,uSurf[0].y+off_/5.6,vec3(uSurf[0].z,uSurf[0].w,uSurf[1].y))*in_;
    }
    if (uSurf[0].x>.5 && weight>0.) {
        vec3 a=surfPoint(metres); float roll_=gRoll, rise_=gRise; vec2 ahead_=gAhead; vec3 b=surfPoint(metres+vec2(.12,0.)), e=surfPoint(metres+vec2(0.,.12));
        float deep=textureLod(tTop,surfUV(metres),0.).y, small=smoothstep(.25,1.6,deep);
        vN=normalize(cross(e-a,b-a));
        if (roll_>0.) { vec3 round_=normalize(vec3(ahead_.x*(1.12-rise_),.22+.95*rise_*rise_,ahead_.y*(1.12-rise_))); float lean_=1.-smoothstep(.80,.97,abs(vN.y)); vN=normalize(mix(vN.y<0. ? -vN : vN,round_,roll_*max(lean_,.0))); }
        vThick=max(0.,a.y-uSurf[1].x);
        D=mix(D,vec3((a.x-metres.x)*434./uOGeo.y+D.x*small*.4,a.y*434./uOGeo.y+D.y*small*.35+.003*step(.0005,deep),(a.z-metres.y)*434./uOGeo.y+D.z*small*.4),weight);
        bank=max(bank,weight);
    } else if (weight>0.) {
        vec4 water=swashWater(uv,uCoast[0].z);
        float lip=.004*smoothstep(.002,.009,water.x)*(1.-smoothstep(.009,.034,water.x));
        D=mix(D,vec3(0.,water.y+lip,0.),weight);
        bank=max(bank,weight);
    }
    if (uWhale[2].w+uWhale[3].w>0.) {                                      // the water swells up before it leaps; and then the ring runs out over the bay
        float free_=smoothstep(.15,1.6,depth), far_=length(metres-uWhale[2].xy), q_=(far_-uWhale[2].z)/(4.5+.05*uWhale[2].z), near_=length(metres-uWhale[3].xy)/max(uWhale[3].z,1.);
        D.y+=uWhale[2].w*free_*(1.45*exp(-q_*q_)-.75*exp(-(q_+1.8)*(q_+1.8))+.35*exp(-(q_+3.6)*(q_+3.6)));
        D.y+=uWhale[3].w*free_*exp(-near_*near_*1.4)*mix(1.9*exp(-max(uWhale[4].z,0.)*.8),-1.6*exp(-uWhale[4].z*1.3)+.45*sin(metres.x*.83+uCoast[0].x*2.1)*sin(metres.y*.71-uCoast[0].x*1.7),uWhale[4].w);
    }
    if (int(uODbg.x + 0.5) == 6) D = vec3(0.0);
    vec3 W = vec3(p.x + D.x * uOGeo.y, uOCam.w - D.y * uOGeo.y + dist * dist * uOGeo.x, p.y + D.z * uOGeo.y);
    // where the floor lies just under the water, the troughs stay over it (or it showed through them, dark patches)
    if (bank<.01) W.y = min(W.y, uOCam.w + depth * uOGeo.y - 40.0);
#ifdef LENS_PROBE
    {
        vec2 off=(W.xz-uOCam.xz)/uOGeo.y; float gone=dot(off,off);
        if (gone<2.4 && vShare>.4) { int high=max(1,int(((uOCam.w-W.y)/uOGeo.y+50.)*1000.)); atomicMax(felt[1],high); if (gone<.045) atomicMax(felt[0],high); }
    }
#endif
    vW = W;
    vXZ = p;
    vM = vec3(mk.x, depth, D.y);
    vec3 q = W - uOCam.xyz;
#ifdef SURF_MESH
    q *= 1. - min(.004, 5. / max(length(q), 1.));           // (over the sand it lies on, by a finger's breadth toward the eye)
#endif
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
layout(location=50) uniform vec4 uOTide;      // metres over the built sea
out vec4 fragColor;
void main() {
    ivec2 at = ivec2(gl_FragCoord.xy - uOScene.xy);
    float d = texelFetch(uOSceneDep, at, 0).r;
    if (d >= 0.9999999) discard;
    vec2 uv = (vec2(at) + 0.5) / uOScene.zw;
    vec4 v = uOIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    vec3 q = v.xyz / v.w;
    vec3 w = vec3(uOV[0].w, uOV[1].w, uOV[2].w) + q.x * uOV[0].xyz + q.y * uOV[1].xyz + q.z * uOV[2].xyz;
    float v_=(w.z-499712.)/1024., k_=max(clamp((v_-112.)/46.,0.,1.),clamp((-34.-v_)/46.,0.,1.)), tide_=uOTide.x*(1.-k_*k_*(3.-2.*k_));
    bool body = abs(w.y - (uOSink.x + uOSink.w)) < 12.0 && tide_ > -.25 && !(v_ > 0. && w.x > -184320.);      // (the town's bay never had one: it cut whoever stood in the water)
    // (at the ebb there is nothing there but who walks on the sand)
    if ((w.y < uOSink.x + uOSink.z - 434.*tide_ && !body) || (length(q) < uOSink.y && !body)) discard;
    if (w.x > uODry.x && w.z > uODry.y && w.x < uODry.z && w.z < uODry.w) discard;
    vec4 there = texture(uOMask, (w.xz - uOMaskO.xy) * uOMaskO.zw);
    if (there.r * there.a < 0.5) discard;   // (no sea drawn there)
    fragColor = vec4(0.0);
    gl_FragDepth = 1.0;
}
)GLSL";

// 5. Its colour (after home_sky_glsl.h's air and clouds, rk_dec / rk_enc).
const char* const kFs = MURK_LAW R"GLSL(
layout(location=96) uniform vec4 uCoast[3];
layout(location=124) uniform vec4 uLens;           // 1 the lens is under it; how much of the murk is ours (murk.h)
layout(location=115) uniform vec4 uWhale[8];       // the great whale (whale.h): snout over the sea, its light under water; tail; ring: middle, how far, how strong; the water it stirs; the way it lay, since when, fallen; three lights
)GLSL"
#include "city_shore.inl"
R"GLSL(
#define SHORE_NOISE rk_anoise
)GLSL"
#include "city_shore_foam.inl"
#include "swash_read.inl"
#include "swash_foam.inl"
R"GLSL(
in vec3 vW;
in vec2 vXZ;
in vec3 vM;
in float vCalm;
in float vShare;
in float vDh;
in vec3 vN;
in float vThick;
uniform vec4 uOCam;
layout(location=99) uniform vec4 uVisits[11];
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
    if (uCloudSet[0].x > .5) { vec4 q = rk_clouds_at(r, 1.5); return (c + rk_atm_stars(r) * 0.6) * (1.0 - q.a) + q.rgb; }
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
// How much of a light in the sky is to be seen from here: what stands before it (a ship, the pier, the land) takes its glitter away.
uniform vec4 uOV[4];
uniform mat4 uOP;
float rk_ocean_open(vec3 l) {
    vec4 c = uOP * vec4(dot(uOV[0].xyz, l), dot(uOV[1].xyz, l), dot(uOV[2].xyz, l), 0.0);
    if (c.w <= 0.0) return 1.0;
    vec2 s = c.xy / c.w * 0.5 + 0.5, a = vec2(uOScene.w / uOScene.z, 1.0) * 0.011;
    float open = 0.0;
    for (int i = 0; i < 9; ++i) {
        vec2 q = s + vec2(float(i % 3) - 1.0, float(i / 3) - 1.0) * a;
        open += q.x <= 0.0 || q.y <= 0.0 || q.x >= 1.0 || q.y >= 1.0 || textureLod(uOSceneDep, q, 0.0).r >= 0.9999999 ? 1.0 : 0.0;
    }
    return mix(0.06, 1.0, open / 9.0);
}
// The brighter it gets the paler, as an eye and a film have it: gold, and white in the middle, never a flat yellow.
vec3 rk_ocean_glare(vec3 c) {
    float m = max(c.r, max(c.g, c.b));
    return mix(c, vec3(1.0, 0.94, 0.84) * m, 0.82 * m / (m + 0.7)) / (1.0 + 0.45 * m);
}
float rk_ofbm(vec2 p) { return rk_anoise(p) * 0.55 + rk_anoise(p * 2.13 + 7.1) * 0.3 + rk_anoise(p * 4.7 + 3.3) * 0.15; }
)GLSL"
R"GLSL(
// The lace of a raft: walls between bubbles, their edges as crinkled as the bubbles they are made of. One lace carried by the water:
// two traces of it are joined BEFORE it is cut, so there is one edge and never a ghost of a second.
float laceRaw(vec2 p) {
    vec2 q=p*vec2(.33,.41);
    return texture(tFroth,q).r*.60+texture(tFroth,q.yx*3.7+.37).r*.25+texture(tFroth,q*12.7+.11).r*.15;
}
float laceOn(vec2 p,vec2 v,float t,float cover) {
    float a=fract(t*.31), b=fract(a+.5), w=abs(2.*a-1.);
    float r=mix(laceRaw(p-(a-.5)*v*3.2),laceRaw(p+vec2(1.7,.6)-(b-.5)*v*3.2),w);
    r=clamp(.5+(r-.5)/sqrt(w*w+(1.-w)*(1.-w)),0.,1.);
    vec2 q=p*vec2(.33,.41); float lod=log2(max(max(length(dFdx(q)),length(dFdy(q)))*512.,1e-4)), soft=mix(.24,1.,smoothstep(.5,5.,lod));
    return smoothstep(0.,1.,clamp((r+cover*(1.+soft)-1.)/soft,0.,1.));
}
// The bubbles themselves, a finger's breadth and less: x how high the skin stands there, y how much of them this pixel still shows.
vec2 bubbles(vec2 p) {
    vec2 q=p*3.1; float lod=log2(max(max(length(dFdx(q)),length(dFdy(q)))*512.,1e-4)), near_=1.-smoothstep(1.2,4.2,lod);
    float big=1.-texture(tFroth,q).r, tiny=1.-texture(tFroth,q.yx*2.9+.21).r;
    return vec2(big*.62+tiny*.38,near_);
}
layout(location=110) uniform vec4 dryBoat; // JOY boat
uniform vec4 uODry;        // world x0 z0 x1 z1: a hull keeps the sea out of there
void main() {
    vec2 hullDelta=(vW.xz-dryBoat.xy)/434.; // JOY boat
    float bow=dot(hullDelta,dryBoat.zw);
    if(dot(dryBoat.zw,dryBoat.zw)>.5 && bow> -3.53 && bow<3.32 &&
       abs(dot(hullDelta,vec2(dryBoat.w,-dryBoat.z)))<.93-.43*max(0.,bow-1.55)) discard;
    if (vM.x < 0.5 || vShare < 0.004 || (vW.x > uODry.x && vW.z > uODry.y && vW.x < uODry.z && vW.z < uODry.w)) discard;
    vec2 beach = (vW.xz+vec2(184320.,-499712.))/434.;
    vec2 home_ = (vXZ+vec2(184320.,-499712.))/434.;         // where this water lies in the grid, before a lip was thrown
#ifdef SURF_MESH
    if (surfShare(home_)<=0.) discard;
#else
    if (surfShare(home_)>.0 && home_.x<surfEnd(home_.y)-.4 && home_.y>.3 && home_.y<SURF_N.y*SURF_DX-.3) discard;
#endif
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
    // Keep breaking crests offshore. Use the same FFT compression and
    // advected pattern as the surface, reducing contrast at the horizon.
    foam*=mix(1.,.76,smoothstep(16000.,128000.,d)); var*=1.+.9*smoothstep(1500.,12000.,d);
    vec2 sl = vec2(der.x / max(1.0 + der.z, 0.2), der.y / max(1.0 + der.w, 0.2));
    vec4 coast = oceanBank(beach,uCoast[0].z);
    float time = uCoast[0].x, hour = uCoast[0].y;
    float fine = 1.-smoothstep(12500.,46000.,d);
    vec4 swell = abs(coast.z)>.04 ? shoreWave(beach,coast,time) : vec4(0.);
    float sheet=max(0.,coast.y+(uOCam.w-vW.y)/434.);
    sl *= (1.-.73*vCalm)*mix(1.,.18+.67*smoothstep(.05,1.,sheet),swell.w);
    if (swell.w>.01) {
        float k = swell.w*swell.x*(.3+.7*max(0.,swell.y));
        vec3 face = cross(dFdx(vW),dFdy(vW));
        sl += clamp(face.xz/(abs(face.y)+.01)*sign(face.y),vec2(-.48),vec2(.48))*k;
    }
    vec3 feet = footWater(beach,uCoast[1],time)+footWater(beach,uCoast[2],time);
    vec2 uvBank=swashUV(beach);
    float phaseBank=uCoast[0].z;
    vec4 skinBank=swashSkin(uvBank,phaseBank),flow=vec4(0.);
    float amount=skinBank.w;
    float stir=0., breaks=0.; vec2 calmly=vec2(0.); vec3 ground_=vec3(0.);
#ifdef SURF_MESH
    {
        // the edge is no line: what lies in the sand's own small hollows runs ahead, and lags on its rises
        amount=surfShare(home_); vec4 t=texture(tTop,surfUV(home_)); skinBank=vec4(texture(tSkin,surfUV(home_)).x,0.,0.,amount);
        vec4 k=texture(tSkin,surfUV(home_)); stir=k.y; breaks=k.z; flow=vec4(t.y,t.x,t.zw);
        float rough_=(srfNoise(home_*7.3)-.5)*.0052+(srfNoise(home_*2.1+3.)-.5)*.0070+(srfNoise(home_*23.)-.5)*.0016;
        flow.x+=rough_*(1.-smoothstep(.006,.05,flow.x)); if (flow.x<=.0004) discard;
        sheet=mix(sheet,flow.x,amount);
        float ta=fract(time*.45), tb=fract(ta+.5); vec2 went=flow.zw*957.;
        vec2 rip=mix(texture(uODer,vec3((vXZ-(ta-.5)*went)*uOCas[2].x,2.)).xy,texture(uODer,vec3((vXZ-(tb-.5)*went)*uOCas[2].x*1.37+.3,2.)).xy,abs(2.*ta-1.));
        vec3 g=normalize(vN); vec2 own=-g.xz/max(abs(g.y),.05)*sign(g.y+1e-5);
        // its rounded brow: the last finger's breadth stands on the sand like the rim of a drop
        float h1=texture(tTop,surfUV(home_+vec2(.05,0.))).y-texture(tTop,surfUV(home_-vec2(.05,0.))).y, h2=texture(tTop,surfUV(home_+vec2(0.,.05))).y-texture(tTop,surfUV(home_-vec2(0.,.05))).y;
        own+=normalize(vec2(h1,h2)+1e-6)*.42*(1.-smoothstep(.0004,.0055,flow.x))*fine;
        calmly=clamp(own,vec2(-3.),vec2(3.))+rip*.10; sl=mix(sl,clamp(own,vec2(-3.),vec2(3.))+rip*mix(.30,.75,smoothstep(.02,.5,sheet))*smoothstep(.002,.02,sheet)*(1.+stir),amount);
        feet.xy*=1.-.45*amount; swell.w=max(swell.w,amount);
    }
#endif
    if (amount>0. && uSurf[0].x<.5) {
        flow=swashWater(uvBank,phaseBank);
        sheet=mix(sheet,flow.x,amount);
        vec2 ex=vec2(1./288.,0.),ez=vec2(0.,1./832.);
        vec2 slopeBank=vec2(swashWater(uvBank+ex,phaseBank).y-swashWater(uvBank-ex,phaseBank).y,
                            swashWater(uvBank+ez,phaseBank).y-swashWater(uvBank-ez,phaseBank).y)*(434./256.);
        // the finest grid's own ripples, carried by the current; they lie down where the water is a skin
        float ta=fract(time*.45), tb=fract(ta+.5);
        vec2 went=flow.zw*957., rip=mix(texture(uODer,vec3((vXZ-(ta-.5)*went)*uOCas[2].x,2.)).xy,
                                       texture(uODer,vec3((vXZ-(tb-.5)*went)*uOCas[2].x*1.37+.3,2.)).xy,abs(2.*ta-1.));
        slopeBank+=rip*.55*smoothstep(.004,.12,sheet);
        sl=mix(sl,clamp(slopeBank,vec2(-.55),vec2(.55)),amount);
        feet*=1.-amount;
        swell.w=max(swell.w,amount);
    }
    sl+=feet.xy;
    if (coast.w<2.5) sl+=.052*vec2(sin(coast.w*13.-time*4.6),cos(coast.w*16.-time*5.1))*exp(-coast.w);
    vec3 n = normalize(vec3(-sl.x, -1.0, -sl.y));
#ifdef SURF_MESH
    {   // a face that leans over has no slope: its own normal, with the ripples and the brow laid on it
        vec3 g=normalize(vN); g.y=-g.y; vec2 rest=sl+vec2(-g.x,-g.z)/max(abs(g.y),.05)*sign(g.y);
        if (abs(g.y)<.80) n=normalize(mix(normalize(g-vec3(rest.x,0.,rest.y)*.35),n,smoothstep(.62,.80,abs(g.y))));
        if (dot(n,ray)>0.) n=normalize(n-ray*(dot(n,ray)+.04));
    }
#endif
    bool under_=uLens.x>.5;
    if (under_) n = -n;      // seen from beneath (which way round the triangles run is not to be trusted: the town turns it, and the whole sea was one mirror)
    vec3 V = -ray;
    float nv = clamp(dot(n, V), 1e-3, 1.0);
    if (under_) {
        // From beneath: straight up one looks out through a round window with all the sky in it, drawn together at its rim; round that window
        // the surface is a mirror, and shows the bed and the depth of the water. Foam lies on it like clouds with the light behind them.
        vec3 l_=ATM_SUN.xyz*vec3(1.,-1.,1.), sw_=murkSun(l_), fall_=murkFall(ATM_AMB.rgb,ATM_SUNC.rgb*ATM_SUN.w,l_.y,ATM_MOONC.rgb);
        float storm_=ATM_SUNP.w, s2_=1.777*(1.-nv*nv), soft_=min(.045+1.2*var+.12*smoothstep(1500.,12000.,d),.30), open_=1.-smoothstep(1.-soft_,1.+soft_*.7,s2_);
        vec3 t_=s2_<.999 ? refract(ray,n,1.333) : normalize(ray-n*dot(ray,n)+1e-5); t_.y=min(t_.y,-.02); t_=normalize(t_);
        vec3 over_=mix(rk_ocean_sky(t_),ATM_FOG.rgb,smoothstep(0.,.22,ATM_PHASE.w));
        vec2 at_=(gl_FragCoord.xy-uOScene.xy)/uOScene.zw+n.xz*.05; float sd_=rk_scene_dist(at_);       // what stands over the water: the pier, a hull
        if (sd_<1e11 && sd_>d+60.) over_=mix(over_,rk_dec(textureLod(uOSceneCol,at_,0.).rgb),.92*exp(-sd_/26000.));
        float sunny_=ATM_SUN.w*rk_cloud_shade(vec3((vXZ-vec2(-180.,488.)*1024.)/434.,0.).xzy), to_=max(dot(t_,ATM_SUN.xyz),0.);
        over_+=ATM_SUNC.rgb*sunny_*(pow(to_,900.)*3.5+pow(to_,70.)*.10);
        float rim_=sqrt(max(1.-min(s2_,1.),0.)), fr_=.02+.98*pow(1.-rim_,5.);
        vec3 m_=reflect(ray,n); m_.y=max(m_.y,.03); m_=normalize(m_); float deep_=sheet<.02 ? 4. : clamp(sheet,.3,14.), way_=min(deep_/m_.y,60.);
        vec3 gone_=exp(-murkPer(storm_)*way_), floor_=fall_*vec3(.30,.26,.17)*murkDown(deep_,storm_);
        vec3 mirror_=floor_*gone_+murkGlow(m_*vec3(1.,-1.,1.),sw_,fall_,sunny_*(1.-storm_),deep_*.4,storm_)*(1.-gone_);
        vec3 col_=mix(mirror_,over_*vec3(1.02,1.20,1.14),open_*(1.-fr_));
        float lace_=0., lump_=1.;
#ifdef SURF_MESH
        { vec4 k_=texture(tSkin,surfUV(home_)); float heap_=k_.z*smoothstep(.10,.50,k_.w), M_=2.9*k_.x*k_.x+3.4*heap_*(.45+.75*srfNoise(home_*2.7)), cover_=1.-exp(-.62*M_);
          lace_=max(laceOn(home_+vec2(clamp(flow.y,-1.,2.)*1.1,0.),vec2(0.),time,cover_),smoothstep(2.6,4.2,M_));
          lump_=.62+.55*srfNoise(home_*vec2(5.1,4.2)+vec2(time*.7,0.))+.28*srfNoise(home_*11.3); }
#else
        { float p_=rk_ofbm(vXZ/900.0+ATM_SUNC.w*vec2(.02,-.015)); lace_=clamp(foam*uOShade.y*smoothstep(.25,.7,p_+foam*.3),0.,1.); lump_=.7+.6*p_; }
#endif
        col_=mix(col_,fall_*vec3(.98,1.04,1.)*.92*lump_,clamp(lace_,0.,.93));
        if (uSurf[1].w>0.) col_+=vec3(.002,.085,.30)*uSurf[1].w*lace_*(.5+lump_);
        float top_=max(col_.r,max(col_.g,col_.b)), k2_=top_<.72 ? top_ : .72+.28*(1.-exp(-(top_-.72)/.28)); col_*=k2_/max(top_,1e-4);
        fragColor=vec4(uOShade.w>.5 ? rk_enc(max(col_,vec3(0.))) : max(col_,vec3(0.)),1.);
        return;
    }
)GLSL"
R"GLSL(
    // the far sea: rough at the grazing look, its glitter wide
    float F = 0.02 + 0.98 * pow(1.0 - nv, 5.0) / (1.0 + 6.0 * var);
#ifdef SURF_MESH
    F*=mix(1.,smoothstep(.02,.16,flow.x),1.-smoothstep(.45,.80,abs(normalize(vN).y)));      // the brow of a tongue on the sand is torn water, not a pane
#endif
    vec3 r = reflect(ray, n);
    r = normalize(vec3(r.x, min(r.y, -0.004) - .30*(1.-.85*amount)*smoothstep(700., 7000., d)*(1.-smoothstep(.0,.5,-r.y)), r.z));
    float dim = smoothstep(0.0, 0.22, ATM_PHASE.w);   // in fog the mirror shows fog, and nothing is seen through the water
    vec3 sky = mix(rk_ocean_sky(r), ATM_FOG.rgb, dim);
    // the water itself: its own colour (the light it scatters back) and, where it is shallow, the sea bed through it
    vec3 body = (ATM_AMB.rgb + ATM_SUNC.rgb * 0.15 * max(0.0, -ATM_SUN.y) + ATM_MOONC.rgb * 0.05) * vec3(0.030, 0.078, 0.096);
    vec2 suv = (gl_FragCoord.xy - uOScene.xy) / uOScene.zw;
    vec2 ruv = suv + vec2(n.x, n.z) * 0.035 * (1.0 - smoothstep(4000.0, 30000.0, d));
    ruv=mix(ruv,suv,swell.w*(1.-smoothstep(.0,.83,sheet)));
    float bd = rk_scene_dist(ruv);
    if (bd < d) { ruv = suv; bd = rk_scene_dist(suv); }
    float bed_d = rk_scene_dist(suv);
    float thick = max(bd - d, 0.0) / uOGeo.y;                          // metres of water along the look
    float below = bed_d > 1e11 ? 99.0 : max(ray.y * (bed_d - d), 0.0) / uOGeo.y;   // and straight down
    vec3 refr = body;
    // (the floor as the world drew it, its fog taken out again: far off the game's own fog had made it black)
    float seen = bd < 1e11 ? exp(-pow(bd / uOHaze.x, uOHaze.y)) : 0.0;
    if (seen > 0.2) {
        vec3 T = exp(-thick * (vec3(0.46, 0.075, 0.055) + .42*step(-700.,beach.y)));       // (the town's bay is no lagoon: chalk and weed in it)
        vec3 bed = max(rk_dec(textureLod(uOSceneCol, ruv, 0.0).rgb) - uOFog.rgb * (1.0 - seen), vec3(0.0)) / seen;
        refr = mix(body, bed * T + body * (1.0 - T), smoothstep(0.2, 0.6, seen) * (1.0 - dim));
    }
    if (swell.w>.005) {
        vec3 lightBed=ATM_AMB.rgb*1.45+ATM_SUNC.rgb*.53*max(0.,-ATM_SUN.y)+ATM_MOONC.rgb*.25;
        float depth=max(.0,min(sheet,below));
        vec3 green=lightBed*mix(vec3(.107,.113,.071),vec3(.025,.094,.078),smoothstep(.08,1.22,depth));
        green=mix(green,body*1.12,smoothstep(.5,2.5,max(depth,min(sheet,3.)*step(98.,below))));      // (and out where it is deep, the colour of the open sea: no line between the two)
        float cover=1.-exp(-depth*1.36);
        vec3 bottom=mix(refr,green,cover*.72);
        if (below>sheet+1.5) bottom=green;
        refr=mix(refr,bottom,swell.w);
    }
    if (amount>0. && bed_d<1e11) {
        // Over the sand a hand's depth is glass, a knee's is tea with milk: what the swell stirs up. The bed moves in it and the sun
        // draws its net on it.
        vec2 there_=suv+n.xz*min(.022,sheet*.07)*fine; float to_it=rk_scene_dist(there_);
        if (to_it<d) { there_=suv; to_it=bed_d; }
        vec3 under=max(vec3(0.),rk_dec(textureLod(uOSceneCol,there_,0.).rgb)-uOFog.rgb*(1.-seen))/max(.2,seen);
        vec3 fall=mix(ATM_AMB.rgb,vec3(dot(ATM_AMB.rgb,vec3(.25,.6,.15))),.5)*1.35+ATM_SUNC.rgb*.40*max(0.,-ATM_SUN.y)+ATM_MOONC.rgb*.25;
        ground_=under; vec2 cp=beach+n.xz*sheet*1.6;
        float net=min(texture(tFroth,cp*.23+time*vec2(.017,.011)).r,texture(tFroth,cp.yx*.19-time*vec2(.013,.019)).r);
        under*=1.+1.5*smoothstep(.58,.97,net)*smoothstep(.02,.16,sheet)*exp(-sheet*1.1)*fine*ATM_SUN.w*max(0.,-ATM_SUN.y);
        vec3 murk=fall*mix(vec3(.060,.063,.044),vec3(.021,.066,.058),smoothstep(.12,1.15,sheet));
#ifdef SURF_MESH
        // Clear as glass where it lies still, tea with milk where it was stirred: sand and air in it.
        murk=fall*mix(vec3(.018,.038,.031),vec3(.066,.068,.050),smoothstep(.05,.55,stir)*(1.-.6*smoothstep(.4,1.4,sheet)));
        murk=mix(murk,body*1.12,smoothstep(.7,2.8,sheet)*(1.-.7*smoothstep(.05,.5,stir)));
        // (only so much water as lies before what is seen: who swims a hand under it is not as dim as the bed)
        float path=min(sheet/max(.5,sqrt(1.-(1.-nv*nv)*.56)),to_it<1e11 ? max(to_it-d,0.)/uOGeo.y : 99.), thickens=mix(.42,3.0,smoothstep(.05,.7,stir))+.3*smoothstep(.5,2.,sheet);
        vec2 to_=(home_+ATM_SUN.xz/max(.25,-ATM_SUN.y)*(sheet+.012)-uSurf[2].xy)*uSurf[2].w;
        under*=1.-.5*(1.-exp(-1.1*textureLod(tLather,to_,1.).r))*ATM_SUN.w*step(max(abs(to_.x-.5),abs(to_.y-.5)),.48);
        refr=mix(refr,under*exp(-path*vec3(1.5,.65,.55)*(1.+stir*1.5))*exp(-path*thickens*.35)+murk*(1.-exp(-path*thickens)),amount*(1.-dim));
#else
        refr=mix(refr,under*exp(-sheet*vec3(2.5,1.7,1.9))+murk*(1.-exp(-sheet*2.4)),amount*(1.-dim));
#endif
    }
    vec3 col = sky * F + refr * (1.0 - F);
    // the sun's and the moon's glitter, as rough as the waves this pixel covers
    float m2 = max(var*mix(1.,.16,amount*(1.-smoothstep(.03,.40,sheet))), mix(2.5e-3,7.e-4,amount));
    float clear_ = rk_cloud_shade(vec3((vXZ - vec2(-180.0, 488.0) * 1024.0) / 434.0, 0.0).xzy);      // pools of light under the gaps of the clouds, dark water between
    refr *= mix(1.0, .45 + .55 * clear_, uCloudSet[7].w); vec3 pools = refr * (1.0 - F);
    vec3 glit = clear_ * rk_ocean_spec(ray, n, ATM_SUN.xyz, ATM_SUNC.rgb, m2) * ATM_SUN.w, gleam = rk_ocean_spec(ray, n, ATM_MOON.xyz, ATM_MOONC.rgb, m2) * ATM_MOON.w;
#ifdef SURF_MESH
    // On a sheet a hand deep the sun is no lamp under glass: it breaks into sparks that come and go with the ripples.
    { float thin_=amount*(1.-smoothstep(.10,1.1,sheet)); vec2 at_=home_-flow.zw*fract(time*.37)*.5;
      float spark=srfNoise(at_*vec2(7.,11.)+vec2(time*1.7,-time*1.1))*.55+srfNoise(at_.yx*vec2(23.,17.)-time*2.1)*.45;
      vec3 broad=clear_*rk_ocean_spec(ray,n,ATM_SUN.xyz,ATM_SUNC.rgb,m2+.012)*ATM_SUN.w;
      glit=mix(glit,min(broad*.10+min(broad,vec3(3.))*1.2*smoothstep(.60,.80,spark),vec3(1.6)),thin_); }
#endif
    // More facets catch the low light than fit in a distant pixel.
    // Keep the open-water occlusion test for both the narrow and broad lobes.
    if (beach.x>740. && beach.y<510. && beach.y>0.) {
        float full=smoothstep(.91,.996,.5-.5*dot(ATM_MOON.xyz,ATM_PHASE.xyz));
        if (full>0. && ATM_MOON.w>0.) {
            vec3 silver=rk_ocean_spec(ray,n,ATM_MOON.xyz,ATM_MOONC.rgb,m2+.039);
            gleam+=full*(gleam*.65+silver*ATM_MOON.w*1.6);
        }
        float low=1.-smoothstep(.025,.15,abs(ATM_SUN.y));
        if (low>0. && ATM_SUN.w>0.) glit+=low*.26*ATM_SUN.w*rk_ocean_spec(ray,n,ATM_SUN.xyz,ATM_SUNC.rgb,m2+.027);
    }
    if (dot(glit, vec3(1.0)) > 0.004) glit = rk_ocean_glare(glit * rk_ocean_open(ATM_SUN.xyz)) * mix(1.,.42,smoothstep(.12,.55,-ATM_SUN.y)*(1.-.6*amount));
    if (dot(gleam, vec3(1.0)) > 0.002) gleam *= rk_ocean_open(ATM_MOON.xyz);
    col += (glit + gleam) * (1.0 - 0.94 * smoothstep(0.0, 0.12, ATM_PHASE.w));       // (in fog no light has an edge)
    // the light through the crests, looking toward a low sun
    vec3 sh = normalize(vec3(ATM_SUN.x, 0.0, ATM_SUN.z) + 1e-5);
    float back = pow(max(dot(ray, sh), 0.0), 4.0) * smoothstep(-0.1, 1.2, vM.z) * (1.0 - F);
    col += ATM_SUNC.rgb * vec3(0.12, 0.22, 0.16) * 0.03 * back * ATM_SUN.w * smoothstep(0.0, 0.08, -ATM_SUN.y + 0.02);
)GLSL"
R"GLSL(
    // foam: where the waves fold (the grids' own, fading behind the crests) and along the shore, in broken patches
    // On a wide flat strand a hand's depth of water reaches many metres. Foam belongs to the water's edge, so the depth is
    // read against the slope of the floor: as far from the edge as it would lie on a beach of one in ten.
    vec2 dpx = dFdx(vXZ) / uOGeo.y, dpy = dFdy(vXZ) / uOGeo.y;
    float dbx = dFdx(below), dby = dFdy(below), area = dpx.x * dpy.y - dpx.y * dpy.x;
    float slope = abs(area) > 1e-9 ? length(vec2(dbx * dpy.y - dby * dpx.y, dby * dpx.x - dbx * dpy.x)) / abs(area) : 1.0;
    float steep = clamp(slope * 10.0, 0.015, 1.0);
    float edge_d = below > 90.0 ? below : below / steep;
    float pat = rk_ofbm(vXZ / 900.0 + uOCam.w * 0.0 + ATM_SUNC.w * vec2(0.02, -0.015));
    float shore = (1.-swell.w)*uOHaze.w * mix(0.35, 1.0, steep) * (1.0 - smoothstep(0.05, 0.9, edge_d)) * (1.0 - smoothstep(0.0, 1.2, vM.y)) * (1.0 - vCalm);
    float wave = 0.5 + 0.5 * sin(ATM_SUNC.w * 0.9 - edge_d * 4.0 + pat * 6.0);
    float f = clamp(foam * smoothstep(0.03, 0.35, below) * uOShade.y * smoothstep(0.25, 0.7, pat + foam * 0.3) + shore * (0.4 + 0.6 * wave) * smoothstep(0.2, 0.6, pat), 0.0, 1.0);
    float oceanOpen=(1.-vCalm)*smoothstep(1.2,4.,below)*(1.-swell.w);
    float fold=max(0.,-der.z-der.w);
    float breaking=smoothstep(.115,.46,fold+.31*foam);
    float sprayBand=smoothstep(.31,.75,pat+.23*breaking);
    f=max(f,oceanOpen*breaking*sprayBand*min(.88,uOShade.y*.83));
    f *= 1.0 - smoothstep(48000.0, 265000.0, d) * 0.66;
    vec3 lit = ATM_AMB.rgb * 1.2 + ATM_SUNC.rgb * max(0.0, -ATM_SUN.y) * 0.10 * ATM_SUN.w + ATM_MOONC.rgb * max(0.0, -ATM_MOON.y) * 0.3;
    // On the flattest sand the crest can uncover half a bay. Use
    // vertical clearance at the actual visible floor for the foam's foot.
    float contact=below>sheet+1.5 ? sheet : mix(sheet,below,.78);
    float froth=shoreFroth(beach,coast,swell,time,hour,fine,contact/steep,contact);
    if (edge_d<.48 && swell.w<.01 && (coast.w<2.6 || abs(coast.x)<2.6 || (coast.x>20. && vCalm<.2)))
        froth=max(froth,(1.-smoothstep(.012,.32,edge_d))*smoothstep(.27,.7,pat)*.69);
    f = max(f*(1.-.88*vCalm),min(.96,uOHaze.w*froth+feet.z));
#ifdef SURF_MESH
    {
        // The rafts of bubbles: their plan near by, the grid's own foam further off; heaped where a wave tumbles; a rounded lip where
        // the water runs up. All of it stands a finger high or two, so it has a bright side, a cool side and a shadow.
        vec4 k=texture(tSkin,surfUV(home_)); vec2 w=(home_-uSurf[2].xy)*uSurf[2].w; float in_=1.-smoothstep(.40,.49,max(abs(w.x-.5),abs(w.y-.5)));
        float speed=length(flow.zw), heap=k.z*smoothstep(.10,.50,k.w)*smoothstep(.02,.12,flow.x), far_=2.9*k.x*k.x, e=uSurf[2].w*.035; vec2 drift=flow.zw*min(1.,.8/max(speed,1e-3))*(1.-smoothstep(.03,.35,k.z));
        float plan_=texture(tLather,w).r, wide_=textureLod(tLather,w,3.2).r, M=mix(far_,mix(wide_,plan_,.30)+.10*far_,in_); M=max(M,3.4*heap*(.45+.75*srfNoise(home_*2.7)));
        vec2 gd=vec2(texture(tTop,surfUV(home_+vec2(.07,0.))).y-texture(tTop,surfUV(home_-vec2(.07,0.))).y,texture(tTop,surfUV(home_+vec2(0.,.07))).y-texture(tTop,surfUV(home_-vec2(0.,.07))).y)/.14;
        float g=length(gd); vec2 out_=-gd/max(g,1e-4); float U=dot(flow.zw,out_), dist=flow.x/max(g,.025);
        float wide=mix(.030,.15,srfNoise(home_*1.7+vec2(0.,time*.05)))*mix(.6,1.35,srfNoise(home_*.37)), at_=clamp(dist/wide,0.,1.), bead=sqrt(max(0.,1.-(2.*at_-1.)*(2.*at_-1.)));
        float gate=smoothstep(.03,.40,U)*smoothstep(.22,.62,srfNoise(home_*.9+7.)+.4*k.x)*fine; bead*=gate;
        float patchy=srfNoise(home_*.55+3.)*.6+srfNoise(home_*1.3)*.4, cover=max(mix(.60+.30*patchy,.98,smoothstep(.05,.5,heap))*(1.-exp(-.62*M)),.95*gate*(1.-smoothstep(.85,1.25,dist/wide)));
        vec2 skin_=home_+vec2(clamp(flow.y,-1.,2.)*1.1,0.); float lace=laceOn(skin_,drift,time,cover); lace=max(lace,smoothstep(2.6,4.2,M)*.97);
        float eps=max(.006,.7*length(fwidth(home_))), tall=.008+.014*min(M,2.5);
        float l1=laceOn(skin_+vec2(eps,0.),drift,time,cover), l2=laceOn(skin_+vec2(0.,eps),drift,time,cover);
        vec2 rise=vec2(l1-lace,l2-lace)*tall/eps;
        if (in_>0.) rise+=in_*vec2(texture(tLather,w+vec2(e,0.)).r-texture(tLather,w-vec2(e,0.)).r,texture(tLather,w+vec2(0.,e)).r-texture(tLather,w-vec2(0.,e)).r)*.022/.07;
        rise+=out_*(2.*at_-1.)*gate*step(dist,wide)*1.5;
        // Lumps: a tumbling front is a heap of them, rolling along with it; its skin is followed up the face, not looked at from above.
        float fold=1.; vec2 lumpy=vec2(0.); {
          vec2 went_=normalize(vec2(-1.,0.)+.45*flow.zw/(speed+.35)), h_=(home_-went_*(1.9*min(k.w,9.)*heap)+vec2(clamp(flow.y,-1.,2.)*1.15,0.))*vec2(5.2,4.1);
          h_+=1.3*vec2(srfNoise(h_*.41+3.),srfNoise(h_*.41+19.)); mat2 A=mat2(.8,.6,-.6,.8)*2.63; vec2 h2=A*h_, h3=A*h2; vec2 e1=vec2(.18,0.), e2=vec2(0.,.18);
          float c0=.60*srfNoise(h_)+.32*srfNoise(h2)+.16*srfNoise(h3), c1=.60*srfNoise(h_+e1)+.32*srfNoise(h2+A*e1)+.16*srfNoise(h3+A*(A*e1)), c2=.60*srfNoise(h_+e2)+.32*srfNoise(h2+A*e2)+.16*srfNoise(h3+A*(A*e2));
          float much=heap*3.2+.42*smoothstep(.3,2.2,M)*lace*patchy*patchy; lumpy=vec2(c1-c0,c2-c0)*much; lumpy/=1.+.35*length(lumpy); fold=mix(1.,smoothstep(.12,.78,c0),min(1.,heap*1.1+.14*patchy)); }
        rise/=1.+.45*length(rise);
        vec3 g_=normalize(vN); g_.y=-g_.y; vec3 fn=abs(g_.y)<.80 ? g_ : normalize(vec3(-calmly.x,-1.,-calmly.y)); if (under_) fn=-fn;
        vec2 ah_=normalize(vec2(-1.,0.)+.45*flow.zw/(speed+.35)); vec3 T1=vec3(-ah_.y,0.,ah_.x), T2=cross(fn,T1); T2*=sign(dot(T2,vec3(-ah_.x,-.3,-ah_.y))+1e-5);
        fn=normalize(fn-(T2*lumpy.x+T1*lumpy.y)+vec3(-rise.x,0.,-rise.y)); if (dot(fn,ray)>0.) fn=normalize(fn-ray*(dot(fn,ray)+.02));
        vec2 sunward=ATM_SUN.xz/max(length(ATM_SUN.xz),.05); float climb=-ATM_SUN.y/max(length(ATM_SUN.xz),.05), open_=1.;
        if (in_>0.) for (int i=1;i<=3;++i) { float s_=.022*float(i*i); open_-=.24*smoothstep(0.,.014,.022*(texture(tLather,(home_+sunward*s_-uSurf[2].xy)*uSurf[2].w).r-plan_)-s_*climb*.6); }
        open_*=1.-.30*smoothstep(.0,.5,laceOn(skin_+sunward*.016,drift,time,cover)-lace);
        for (int i=1;i<=4;++i) { float s_=.22*float(i)*(1.+.35*float(i)); open_*=1.-.55*smoothstep(.0,.10,textureLod(tTop,surfUV(home_+sunward*s_),0.).x-flow.y-s_*climb-.03); }
        float ao=1.-.34*clamp((textureLod(tLather,w,3.5).r-plan_)*.7*in_,0.,1.)-.30*(1.-lace)-.25*gate*step(dist,wide)*(1.-bead); ao*=mix(.66,1.,fold); open_*=mix(.66,1.,fold);
        vec2 bub=bubbles(home_-drift*(fract(time*.31)-.5)*0.), b1=bubbles(home_+vec2(.004,0.)), b2=bubbles(home_+vec2(0.,.004));
        vec2 br=vec2(b1.x-bub.x,b2.x-bub.x)*bub.y*.95; fn=normalize(fn+vec3(-br.x,0.,-br.y)); ao*=mix(1.,.62+.48*bub.x,bub.y);
        float grey_=dot(ATM_AMB.rgb,vec3(.25,.6,.15)); vec3 skylight=mix(ATM_AMB.rgb,vec3(grey_),.62)*(1.22+.35*heap), sunlight=ATM_SUNC.rgb*.112*ATM_SUN.w; skylight+=sunlight*(.17+.17*heap);
        float ground=dot(ground_,vec3(.3,.55,.15)), due=.19*dot(skylight+sunlight*max(0.,-ATM_SUN.y),vec3(.3,.55,.15)), near_g=(1.-smoothstep(.25,.9,sheet))*fine;
        open_*=mix(1.,smoothstep(.30,.62,ground/max(due,1e-3)),near_g*ATM_SUN.w); skylight=max(skylight,mix(vec3(ground),ground_,.35)*2.6*near_g*(1.-ATM_SUN.w*smoothstep(0.,.1,-ATM_SUN.y))); skylight+=vec3(.016,.019,.026)*(1.-smoothstep(-.12,.10,-ATM_SUN.y));
        vec3 bright=vec3(.86,.88,.88)*(skylight*ao+sunlight*open_*pow(clamp((dot(fn,ATM_SUN.xyz)+.10)/1.10,0.,1.),1.25)+ATM_MOONC.rgb*.25*max(0.,dot(fn,ATM_MOON.xyz)));
        // the light that comes through the brow of a wave, toward the sun; the sky's through all of it
        float thick_=clamp(vThick*1.35,0.,2.); vec3 through=exp(-thick_*vec3(3.4,1.5,2.6))*smoothstep(.09,.38,vThick)*(1.-F);
        col+=through*(ATM_SUNC.rgb*.24*pow(max(0.,dot(ray,ATM_SUN.xyz)),3.)*ATM_SUN.w+ATM_AMB.rgb*vec3(.08,.15,.09));
        float a_=clamp(lace,0.,.985)*smoothstep(.0,.0012,flow.x); col=mix(col,bright,a_);
        if (uSurf[1].w>0.) {
            // The sea sparkle: one body of light where the wave tumbles, lines in the lace of its foam, and single cells.
            vec2 uv=surfUV(home_); float L=texture(tGlow,uv).r*uSurf[1].w, wide=(textureLod(tGlow,uv,2.6).r*.6+textureLod(tGlow,uv,4.6).r*.7)*uSurf[1].w;
            float patch_=.35+1.15*srfNoise(home_*1.7-flow.zw*fract(time*.31)*.3)*mix(.6,1.5,srfNoise(home_*.45+11.)), grain=mix(1.,.40+.80*fold,min(1.,heap*1.6)), body=min(L,1.)*patch_*(.52+.55*lace+.25*heap)*grain; body=1.5*(1.-exp(-body/1.5));
            float s=0., px=.65*max(length(dFdx(home_)),length(dFdy(home_)));
            for (int i=0;i<3;++i) { float size=i==0 ? .045 : i==1 ? .11 : .27, rad=i==0 ? .0022 : i==1 ? .0036 : .0062; vec2 q=skin_/size+float(i)*7.3, c=floor(q), z=fract(q)-.5; vec4 r=fract(vec4(c.xyx,c.y)*vec4(.1031,.1030,.0973,.1099)); r+=dot(r,r.wzxy+33.33); r=fract((r.xxyz+r.yzzw)*r.zywx);
                float R=max(rad,px)/size, ph=fract(time*(1.1+2.2*r.w)+r.z*9.); z-=(r.xy-.5)*.6; s+=smoothstep(0.,.25,L*1.5+.22*wide+.10*lace*smoothstep(.0,.3,wide+.12)-r.z)*smoothstep(0.,.05,ph)*exp(-ph*5.)*exp(-dot(z,z)/(R*R))*min(1.,rad*rad*6./(max(rad,px)*max(rad,px))); }
            // and what of the wave behind stands in the water before it
            float seen_=0.; { vec2 go_=normalize(r.xz+1e-4); float up_=max(.02,-r.y/max(length(r.xz),.05)); for (int i=0;i<6;++i) { float s_=.35*pow(1.75,float(i)); seen_+=textureLod(tGlow,surfUV(home_+go_*s_),1.2+.4*float(i)).r*(1.-smoothstep(.10,.62,s_*up_)); } seen_*=.30*uSurf[1].w; }
            col+=vec3(.002,.085,.30)*seen_*(F*.9+.02)*(1.-lace);
            float b2=body*body; col*=1.-.55*min(1.,L);
            col+=vec3(.0004,.018,.080)*wide*(.22+1.0*lace)*(.35+.8*patch_)+vec3(.001,.052,.215)*body+vec3(.002,.080,.150)*b2+vec3(.010,.060,.050)*b2*b2+vec3(.12,.50,.68)*s*(.45+1.1*L);
        }
        f=0.; contact=1.;
    }
#else
    if (amount>0.) {
        if (amount>.995 && flow.x<.003) discard;
        float lace=swashNet(beach,flow,skinBank.x,time,fine);
        f=mix(f,lace*uOShade.y,amount);
        contact=mix(contact,flow.x,amount);
    }
#endif
    // The last finger of water has no edge of its own: it thins out over the sand it lies on.
    float skin = swell.w>.01 && bed_d<1e11 && dim<.5 ? (1.-smoothstep(.002,.045,contact))*swell.w*(1.-smoothstep(9000.,26000.,d)) : 0.;
    if (skin>0.) {
        vec3 sand=max(rk_dec(textureLod(uOSceneCol,suv,0.).rgb)-uOFog.rgb*(1.-seen),vec3(0.))/max(seen,.2);
        col=mix(col,sand,skin);
    }
    col = mix(col, lit * vec3(.69,.73,.70), clamp(f,0.,1.));
)GLSL"
R"GLSL(
    float spark_=uSurf[1].w;
    if (spark_>0. && beach.x>740.) {                                       // the sea sparkle beyond the grid at the shore
        float own_=uSurf[0].x>.5 ? 1.-smoothstep(.40,.49,max(abs((beach.x-uSurf[2].x)*uSurf[2].w-.5),abs((beach.y-uSurf[2].y)*uSurf[2].w-.5))) : 0.;
        col+=vec3(.002,.085,.31)*spark_*clamp(f,0.,1.)*(.35+1.3*pat*pat)*(1.-own_);
        if (d<26000.) {                                                    // single fish that dart away: a short streak each
            vec2 g_=beach/2.9, c_=floor(g_); vec4 h_=fract(sin(vec4(dot(c_,vec2(127.1,311.7)),dot(c_,vec2(269.5,183.3)),dot(c_,vec2(419.2,371.9)),dot(c_,vec2(93.7,57.3))))*43758.5453);
            float when_=mod(uCoast[0].x+h_.x*170.,170.);
            if (when_<1.1 && beach.x>815.) {
                vec2 a_=vec2(cos(h_.y*6.283),sin(h_.y*6.283)), q_=(g_-c_-.5)*2.9; float l_=1.15*(1.-exp(-when_*5.)), s_=dot(q_,a_)+.55, o_=abs(dot(q_,vec2(-a_.y,a_.x))+.05*sin(s_*11.+h_.z*6.));
                col+=vec3(.012,.36,.62)*spark_*spark_*(1.-smoothstep(.012,.055+1.2*d/60000.,o_))*smoothstep(0.,.08,s_)*(1.-smoothstep(l_-.10,l_,s_))*exp(-when_*2.6)*(.6+.8*pat);
            }
        }
        if (uSurf[3].w>=0. && d<60000.) for (int i=0;i<2;++i) {            // two dolphins as two torpedoes of light
            float t_=uSurf[3].w-1.1*float(i), dir_=uSurf[3].z, z_=uSurf[3].y+dir_*(4.9*t_+.7*sin(t_*.31+float(i)*2.)), back_=(z_-beach.y)*dir_;
            if (t_<0. || back_<-1.6 || back_>34.) continue;
            float w_=beach.y*.11+2.4*float(i), x_=uSurf[3].x+5.*sin(w_*.55)+1.5*sin(w_*1.31)+2.1*float(i), bend_=.55*cos(w_*.55)+.21*cos(w_*1.31);
            float o_=(beach.x-x_)/sqrt(1.+bend_*bend_), beat_=.17*sin(back_*2.3-t_*9.)*smoothstep(.2,2.5,back_)*exp(-back_*.10);
            float body_=1.-smoothstep(.55,1.,length(vec2(o_/.27,(back_-.1)/1.25)));                                   // the body itself, drawn by the water that slides along it
            float wide_=.10+.045*back_, trail_=back_>0. ? exp(-pow((o_-beat_)/wide_,2.))*exp(-back_/6.5) : 0., fins_=back_>0. ? exp(-pow((abs(o_)-.30-.05*back_)/.07,2.))*exp(-back_/2.2)*.5 : 0.;
            float grain_=.35+1.25*rk_ofbm(vec2(beach.x*5.,beach.y*3.2));
            float all_=(body_*1.15+(trail_*1.1+fins_)*grain_)*smoothstep(0.,1.5,t_)*(1.-smoothstep(56.,70.,t_));
            col+=spark_*(vec3(.003,.16,.44)*all_+vec3(.03,.34,.42)*all_*all_+vec3(.0008,.030,.11)*exp(-o_*o_*.35)*exp(-abs(back_)/4.));
        }
    }
    if (uWhale[0].w+uWhale[2].w+uWhale[3].w+uWhale[5].w+uWhale[6].w+uWhale[7].w>0. && beach.x>740.) {
        vec3 here_=vec3(beach.x,(uOCam.w-vW.y)/434.,beach.y), add_=vec3(0.); float openly_=smoothstep(.0,.35,below); vec2 look_=normalize(ray.xz+1e-4);
        if (uWhale[0].w>0.) {                                              // it glides by under the water: its own shape, drawn in light
            vec3 w_=normalize(vec3(ray.x+n.x*.25,max(ray.y,.02)*1.0+.62,ray.z+n.z*.25)); float deep_=-.5*(uWhale[0].y+uWhale[1].y); vec2 q_=beach+w_.xz/w_.y*max(deep_,.3);
            vec2 a_=uWhale[1].xz, ab_=uWhale[0].xz-a_; float L_=length(ab_); vec2 f_=ab_/max(L_,1e-3), g_=vec2(-f_.y,f_.x); float s_=dot(q_-a_,f_)/L_, o_=dot(q_-a_,g_)/L_, blur_=.010+.0035*deep_;
            o_+=.020*sin(s_*5.-uCoast[0].x*1.35)*(1.-s_);
            float half_=.112*pow(max(sin(clamp(s_*.93+.07,0.,1.)*3.1416),0.),.62)*mix(.42,1.,smoothstep(.0,.52,s_)), d_=abs(o_)-half_; if (s_<0.||s_>1.) d_=length(vec2(o_,s_<0. ? s_ : s_-1.));
            vec2 e_=vec2(s_-.665+.55*(abs(o_)-.09),abs(o_)-.24); float fin_=length(vec2(e_.x/.040,e_.y/.155))-1., tail_=length(vec2((s_+.015+.35*abs(o_))/.034,o_/.17))-1.;
            float body_=1.-smoothstep(-blur_,blur_*1.6,d_), limbs_=max(1.-smoothstep(-.3,.5+20.*blur_,fin_),1.-smoothstep(-.3,.5+20.*blur_,tail_)), halo_=exp(-max(d_,0.)*L_/(3.+deep_*.9));
            float ribs_=.55+.45*smoothstep(.25,.9,abs(sin(o_*150.+sin(s_*9.)*.7)))*smoothstep(.40,.55,s_), dots_=smoothstep(.70,.86,rk_ofbm(vec2(s_*46.,o_*90.)+3.));
            add_+=uWhale[0].w*exp(-deep_*.045)*openly_*(vec3(.004,.17,.56)*(body_*ribs_+limbs_*.85)*1.15+vec3(.10,.55,.70)*body_*dots_*.9+vec3(.002,.055,.21)*halo_*1.3)*(.62+.6*pat);
        }
        for (int i=5;i<8;++i) if (uWhale[i].w>0.) {                        // its light on the waves: a long broken path toward the eye
            vec3 to_=uWhale[i].xyz-here_; float r2_=dot(to_,to_); vec3 l_=to_*vec3(1.,-1.,1.)/sqrt(r2_); vec3 hue_=vec3(.05,.45,1.)*uWhale[i].w;
            add_+=min(rk_ocean_spec(ray,n,l_,hue_*330./(r2_+500.),.016+m2)+rk_ocean_spec(ray,n,l_,hue_*260./(r2_+500.),.12),vec3(.10,.55,.95))+hue_*(12.*max(-l_.y,0.)*vec3(.10,.40,.55)+30.*f*vec3(.5,.8,.9))/(r2_+260.);
        }
        if (uWhale[3].w>0.) {                                              // where it broke the surface the water boils with light
            vec2 b_=beach-uWhale[3].xy; float s_=dot(b_,uWhale[4].xy), o_=dot(b_,vec2(-uWhale[4].y,uWhale[4].x)), r_=length(vec2(s_*mix(1.,.62,uWhale[4].w),o_))/max(uWhale[3].z,1.), net_=rk_ofbm(beach*.33+vec2(uCoast[0].x*.13,0.)), fine_=rk_ofbm(beach*1.7-vec2(0.,uCoast[0].x*.2));
            float lace_=smoothstep(.30,.72,.55*net_+.45*fine_+.42*(1.-r_)); add_+=uWhale[3].w*(1.-smoothstep(.55,1.12,r_+.35*(net_-.5)))*(vec3(.010,.26,.74)*lace_+vec3(.16,.60,.66)*lace_*lace_*lace_+vec3(.002,.07,.24));
        }
        if (uWhale[2].w>0.) {                                              // the ring, and the sparkle it wakes behind it
            float r_=length(beach-uWhale[2].xy)-uWhale[2].z+2.6*(rk_ofbm(beach*.21)-.5)+.9*(rk_ofbm(beach*.9)-.5), w_=.8+.011*uWhale[2].z, front_=exp(-r_*r_/(w_*w_))*(.10+1.5*smoothstep(.25,.75,rk_ofbm(vec2(beach.x*.8+beach.y*.3,beach.y*.8)*1.4))*(.25+1.5*smoothstep(.30,.72,rk_ofbm(beach*5.3+uCoast[0].x*.31)*.6+rk_ofbm(beach*17.-uCoast[0].x*.6)*.4))), behind_=r_<0. ? exp(r_/(9.+.16*uWhale[2].z)) : 0., pts_=smoothstep(.66,.84,rk_ofbm(beach*3.1+uCoast[0].x*.23));
            add_+=uWhale[2].w*openly_*(vec3(.012,.40,1.05)*front_+vec3(.14,.50,.50)*front_*front_+(vec3(.002,.035,.12)*(.3+pat)+vec3(.10,.55,.75)*pts_*.55)*behind_);
        }
        col*=1.-.55*uWhale[1].w; col+=add_;
    }
    if (beach.x>740. && beach.y>0. && beach.y<510.) {
        // Put the V and the lantern track on the displaced sea itself.
        for (int i=1;i<=2;i++) {
            vec4 hull=uVisits[i];
            vec2 delta=beach-hull.xy;
            if (hull.w<.02 || dot(delta,delta)>1156.) continue;
            vec2 fore=vec2(cos(hull.z),sin(hull.z));
            float s=4.2-dot(delta,fore), off=abs(dot(delta,vec2(-fore.y,fore.x)));
            float band=abs(off-.48-.25*s+.79*(pat-.5));
            float wake=smoothstep(-.2,1.4,s)*(1.-smoothstep(4.,32.,s))*(1.-smoothstep(.15,.83+.06*s,band));
            col=mix(col,lit*vec3(.81,.88,.9),wake*hull.w*(.3+.68*pat)); col+=vec3(.006,.24,.66)*uSurf[1].w*wake*(.35+1.1*pat);
        }
        if (beach.y<292. && beach.x<886.)
            col+=vec3(.12,.18,.27)*f*uVisits[5].z*(.66+.34*uVisits[5].w);
        if (uVisits[6].w>0.) {
            col+=uVisits[6].rgb*(.057+.17*f);
            vec2 bearing=normalize(vW.xz-uOCam.xz+vec2(.001));
            float fleck=rk_ofbm(vXZ*vec2(.004,.00084)+time*.72);
            for (int j=7;j<11;++j) {
                vec2 delta=vec2(uVisits[6].w,uVisits[j].w)-beach;
                vec2 dir=delta/max(length(delta),.01);
                float glint=length(bearing-dir)+.21*(pat-.5);
                float track=(1.-smoothstep(.012,.175,glint))*smoothstep(.26,.77,fleck);
                col+=uVisits[j].rgb*track*(.35+4.*fleck*fleck);
            }
        }
        float pod=uVisits[5].y;
        if (pod>1.6 && pod<24. && beach.x>1024. && beach.x<1085. && beach.y>150. && beach.y<250.) {
            // A small broken rim at each back, persisting briefly after it dives.
            for (int i=0;i<4;++i) {
                float a=pod-1.6-.7*float(i);
                float phase=6.28*a/(4.1+.15*float(i));
                float touch=smoothstep(-.38,.96,cos(phase-.53))*smoothstep(0.,.2,a);
                vec2 centre=vec2(443.+.85*float(i)+a*.22,71.+1.16*a+1.7*float(i))*1024./434.;
                vec2 offset=beach-centre;
                float radius=length(vec2(offset.x-.19*offset.y,(offset.y+.43)*.42));
                float ring=1.-smoothstep(.04,.24,abs(radius-.47+.28*(pat-.5)));
                col=mix(col,lit*vec3(.61,.72,.78),touch*ring*pat*.83);
            }
        }
        if (uVisits[0].z>.01) {
            float angle=.785398163*uVisits[0].y;
            vec3 axis=normalize(vec3(sin(angle),-.094,cos(angle)));
            vec3 delta=vec3(beach.x,-5.9+(uOCam.w-vW.y)/434.,beach.y)-vec3(406.774*1024./434.,22.7,181.508*1024./434.);
            float s=dot(delta,axis);
            float foot=(1.-smoothstep(3.,.067*max(s,60.),length(delta-s*axis)))*smoothstep(82.,136.,s)*(1.-smoothstep(260.,360.,s));
            col+=vec3(.21,.29,.35)*foot*uVisits[0].z*(pat+.17);
        }
        if (uVisits[0].x>.5 && uSurf[1].w<=0. && d<13000.) {
            float glow=0.;
            for (int i=0;i<4;++i) {
                vec4 at=i<2 ? uCoast[i+1] : uVisits[i+1];
                vec2 q=beach-at.xy;
                if (dot(q,q)>1.2 || at.w<.01) continue;
                float motes=rk_ofbm(q*36.+sl*2.+time*.56);
                glow+=at.w*exp(-10.*dot(q,q))*(.12+2.1*smoothstep(.57,.81,motes));
            }
            col+=vec3(.015,.82,1.15)*glow;
        }
    }
    // the haze, as the world's shaders put it in (the finish then makes it the air's colour): the same distance as
    // theirs up to the drawn world's reach, thinner over the open sea beyond
    float dh = vDh;   // (the distance the finish will read from the depth: its haze and this one the same)
    float tau = pow(min(dh, uOHaze.z) / uOHaze.x, uOHaze.y) + max(dh - uOHaze.z, 0.0) / (uOHaze.x * uOShade.z);
    {   // the brightest go to white softly, and never to a loud cyan
        float m_=max(col.r,max(col.g,col.b)), k_=m_<.72 ? m_ : .72+.28*(1.-exp(-(m_-.72)/.28)); col*=k_/max(m_,1e-4); col=mix(col,vec3(k_),.85*smoothstep(.80,2.2,m_));
    }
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
    else if (dbg == 10) col = vec3(vShare);
    else if (dbg == 11 && amount>0.) col=vec3(max(0.,flow.z),min(1.,flow.x*3.),max(0.,-flow.z))*.65+vec3(skinBank.x);
    else if (dbg == 12 && amount>0.) col=vec3(skinBank.y,skinBank.z,skinBank.x);
    col = max(col, vec3(0.0));
    fragColor = vec4(uOShade.w > 0.5 ? rk_enc(col) : col, dbg == 7 || dbg == 10 || vShare > 0.995 ? 1.0 : vShare);     // (laid over the basin's own water at its mouth)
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
    if (uCloudSet[0].x > .5) {
        vec4 q = rk_clouds_at(normalize(vec3(ray.x, -0.045, ray.z)), 7.0);
        return mix(rk_atmo(dd) * (1.0 - q.a) + q.rgb, ATM_FOG.rgb, smoothstep(0.0, 0.22, ATM_PHASE.w));
    }
    vec3 c = mix(rk_atmo(dd), rk_deck(dd, n) * 0.85, ATM_ON.z * 0.9);
    return mix(mix(c, rk_atm_photo(dd).rgb, ATM_ON.y), ATM_FOG.rgb, smoothstep(0.0, 0.22, ATM_PHASE.w));
}
)GLSL";
}   // namespace ocean_glsl
