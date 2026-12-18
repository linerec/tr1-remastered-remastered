// The sky over Lara's Home in the picture's finish (rock.cpp kPostFix): GLSL only, so the DLL and the preview tool
// (test/sky_preview.cpp) compile the very same code. sky_atmo.h makes the tables and home_sky.inl the uniforms.
//
// What a sky pixel shows, after the big games' ways and cheap:
// - the air: Hillaire's sky-view table (sky_atmo.h), one read: the blue of noon, the golden and the blue hour, the
//   earth's shadow and the belt of Venus across the sea at sunset, the night under the moon;
// - the photograph (sky_photo.h) as it is at its own hour, crossfaded with the model around it (Forza Horizon's
//   photographed skies), and its clouds at every other hour: what differs from the photograph's clear sky is cloud
//   (or the far land painted in), and keeps its shape and its shading, relit by the ratio of the light falling on a
//   cloud now to the light at the photographed hour (sun and sky, a phase function for the silver lining), the
//   cloud layers of GTA V lit by its time cycle;
// - the sun's and the moon's discs, the stars turning round the pole;
// - the far sea: the sky mirrored by Fresnel's law, its body's colour, the sun's or the moon's glitter path from
//   a rough surface (a Gaussian of the wave slopes, rougher in the rain), the game's moving sea layers kept as detail;
// - overcast (rain, snow): a deck of cloud lit by the sky (the CIE overcast sky: a third as bright at the horizon),
//   drifting; under it at night, the town's lights.
#pragma once

namespace sky_glsl {
const char* const kGlsl = R"GLSL(
uniform sampler2D uAtmLut;     // the air now (rows of the lower half) and at the photographed hour (upper half)
uniform sampler2D uAtmPhoto;   // the photograph's clear sky (rgb, an sRGB texture) and its clouds blurred (a)
uniform vec4 uAtm[15];
#define ATM_ON uAtm[0]     // x on, y the photograph's share, z overcast, w snow rather than rain
#define ATM_SUN uAtm[1]    // xyz toward the sun (world, y down), w its disc
#define ATM_SUNC uAtm[2]   // rgb the sunlight (exposed), w seconds
#define ATM_MOON uAtm[3]   // xyz toward the moon, w its disc
#define ATM_MOONC uAtm[4]  // rgb the moonlight (exposed), w the stars
#define ATM_AMB uAtm[5]    // rgb the sky's light on a cloud (exposed), w the stars' turn (radians)
#define ATM_AMBP uAtm[6]   // rgb the same at the photographed hour, w the town's glow
#define ATM_SUNP uAtm[7]   // rgb the photographed sunlight, w the sea's roughness (0 calm .. 1 storm)
#define ATM_PSUN uAtm[8]   // xyz toward the photographed sun
#define ATM_LANDR uAtm[9]  // rgb the far land's light now over then
#define ATM_DECK uAtm[10]  // rgb the overcast's colour (exposed)
#define ATM_POLE uAtm[11]  // xyz the stars' pole
#define ATM_PTAB uAtm[12]  // the photograph's table: x its first azimuth, y its top elevation, z its bottom
#define ATM_LAND uAtm[13]  // the land painted in: x, y its azimuths, z their fade, w up to (degrees)
#define ATM_CLOUD uAtm[14] // rgb the photographed clouds' mean colour (linear)

vec2 rk_atmo_uv(vec3 d, float upper) {
    float u = atan(d.x, d.z) * .15915494;
    float l = asin(clamp(-d.y, -1., 1.)) * .63661977;
    float v = .5 + .5 * sign(l) * sqrt(abs(l));
    float h = float(textureSize(uAtmLut, 0).y) * .5;
    return vec2(u, (clamp(v * h, .5, h - .5) + upper * h) / (2. * h));
}
vec3 rk_atmo(vec3 d) { return texture(uAtmLut, rk_atmo_uv(d, 0.)).rgb; }
vec3 rk_atmo_p(vec3 d) { return texture(uAtmLut, rk_atmo_uv(d, 1.)).rgb; }
vec4 rk_atm_photo(vec3 d) {
    float az = degrees(atan(d.x, d.z)), el = degrees(asin(clamp(-d.y, -1., 1.)));
    return texture(uAtmPhoto, vec2(fract((az - ATM_PTAB.x) / 360.),
                                   clamp((ATM_PTAB.y - el) / (ATM_PTAB.y - ATM_PTAB.z), 0., 1.)));
}
float rk_atm_land_az(vec3 d) {   // the land's side (the town's too)
    float az = degrees(atan(d.x, d.z));
    if (az < 0.) az += 360.;
    return smoothstep(ATM_LAND.x, ATM_LAND.x + ATM_LAND.z, az) * (1. - smoothstep(ATM_LAND.y - ATM_LAND.z, ATM_LAND.y, az));
}
float rk_atm_land(vec3 d) {
    float el = degrees(asin(clamp(-d.y, -1., 1.)));
    return rk_atm_land_az(d) * (1. - smoothstep(ATM_LAND.w - 1.5, ATM_LAND.w, el));
}
// What differs from the photograph's clear sky (both linear): the same test as laras_home/skyphoto.py's.
float rk_cloud_a(vec3 p, vec3 b) {
    const vec3 Y = vec3(.2126, .7152, .0722);
    float lp = dot(p, Y), lb = dot(b, Y);
    vec3 q = abs(p / (lp + 1e-3) - b / (lb + 1e-3));
    return clamp((abs(lp - lb) / (lb + .01) + .8 * (q.x + q.y + q.z) - .06) / .25, 0., 1.);
}
float rk_hg(float c, float g) { float g2 = g * g; return (1. - g2) / (12.566371 * pow(max(1e-4, 1. + g2 - 2. * g * c), 1.5)); }
// the light on a cloud seen along d: the sky's all round, the light's (l, colour lc) by the phase (the silver lining)
vec3 rk_cloud_lit(vec3 d, vec3 l, vec3 lc, vec3 amb) {
    float c = dot(d, l);
    float ph = mix(rk_hg(c, -.15), rk_hg(c, .6), .65);
    return amb * 2.2 + lc * (.45 + 3. * ph) * smoothstep(-.1, .04, -l.y);
}
vec3 rk_cloud_ratio(vec3 d) {
    vec3 now = rk_cloud_lit(d, ATM_SUN.xyz, ATM_SUNC.rgb, ATM_AMB.rgb) + rk_cloud_lit(d, ATM_MOON.xyz, ATM_MOONC.rgb, vec3(0.));
    vec3 then = rk_cloud_lit(d, ATM_PSUN.xyz, ATM_SUNP.rgb, ATM_AMBP.rgb);
    return clamp(now / max(then, vec3(1e-5)), 0., 6.);
}
float rk_ahash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * .1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float rk_anoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(mix(rk_ahash(i), rk_ahash(i + vec2(1., 0.)), f.x), mix(rk_ahash(i + vec2(0., 1.)), rk_ahash(i + vec2(1., 1.)), f.x), f.y);
}
float rk_afbm(vec2 p) {
    float s = 0., a = .5;
    for (int i = 0; i < 4; ++i) { s += a * rk_anoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= .5; }
    return s / .9375;
}
// the overcast deck toward d (n: its thickness there, 0..1)
vec3 rk_deck(vec3 d, out float n) {
    float el = max(-d.y, 0.);
    vec2 p = d.xz / (el + .1) * .45 + ATM_SUNC.w * vec2(.004, .0017);
    n = mix(.5, rk_afbm(p), smoothstep(.0, .12, el));
    return ATM_DECK.rgb * ((1. + 2. * el) / 3. * 1.45) * (.7 + .55 * n);
}
vec3 rk_atm_stars(vec3 d) {
    float k = ATM_MOONC.w * smoothstep(.02, .2, -d.y);
    if (k <= 0.) return vec3(0.);
    vec3 a = ATM_POLE.xyz;
    float t = ATM_AMB.w;
    vec3 v = d * cos(t) + cross(a, d) * sin(t) + a * dot(a, d) * (1. - cos(t));
    v /= abs(v.x) + abs(v.y) + abs(v.z);
    vec2 p = v.y > 0. ? (1. - abs(v.zx)) * vec2(v.x >= 0. ? 1. : -1., v.z >= 0. ? 1. : -1.) : v.xz;
    vec2 uv = p * 260.;
    vec2 cell = floor(uv);
    float h1 = rk_ahash(cell), h2 = rk_ahash(cell + 17.3), h3 = rk_ahash(cell + 41.9);
    if (h1 < .975) return vec3(0.);
    float r = length(fract(uv) - (.2 + .6 * vec2(h2, h3)));
    float px = 1.25 * uRes.y / .0068;   // (a pixel, in cells)
    float star = 1. - smoothstep(0., 1.4 * px, r);
    float mag = pow((h1 - .975) / .025, 3.);
    float tw = .75 + .25 * sin(ATM_SUNC.w * (3. + 5. * h2) + h3 * 40.);
    return mix(vec3(.75, .85, 1.), vec3(1., .9, .75), h2) * star * (.12 + 2.6 * mag) * tw * k;
}
vec3 rk_atm_lights(vec3 d) {
    float a = acos(clamp(dot(d, ATM_SUN.xyz), -1., 1.));
    const float R = .0075;
    float q = clamp(a / R, 0., 1.);
    float disc = (1. - smoothstep(.85, 1.1, a / R)) * (.6 + .4 * sqrt(1. - q * q));
    vec3 c = ATM_SUNC.rgb * (disc * 60. + 1.4 * exp(-a * 80.)) * ATM_SUN.w;
    float m = acos(clamp(dot(d, ATM_MOON.xyz), -1., 1.));
    c += (vec3(.86, .9, .96) * (1. - smoothstep(.0085, .0105, m)) * .8 + vec3(.55, .65, .85) * .05 * exp(-m * 25.)) * ATM_MOON.w;
    return c;
}
// A light's glitter path on the sea toward d (down): a rough surface's facets (Beckmann's slopes, m), each a mirror
// (Fresnel), the light l of colour lc. Long down the sea under a low light, as the slopes that send it to the eye
// spread over more of the water the flatter one looks.
vec3 rk_glitter(vec3 d, vec3 l, vec3 lc, float m) {
    vec3 h = normalize(l - d);
    float c = max(-h.y, 1e-3), c2 = c * c;
    float D = exp(-(1. - c2) / (c2 * m * m)) / (3.14159 * m * m * c2 * c2);
    float F = .02 + .98 * pow(1. - clamp(dot(h, -d), 0., 1.), 5.);
    return lc * (F * D / (4. * max(d.y, .02)));
}
// the far sea below the horizon (d), det: the game's moving sea as a brightness ratio
vec3 rk_atm_sea(vec3 d, float det) {
    float dep = max(d.y, 1e-4);
    vec3 r = vec3(d.x, -d.y, d.z);
    float F = .02 + .98 * pow(1. - dep, 5.);
    vec3 refl = mix(rk_atmo(r), ATM_CLOUD.rgb * rk_cloud_ratio(r), rk_atm_photo(r).a * .6 * (1. - ATM_ON.z));
    float n;
    refl = mix(refl, rk_deck(r, n) * .9, ATM_ON.z);
    vec3 body = (ATM_AMB.rgb + ATM_SUNC.rgb * .15 * max(0., -ATM_SUN.y)) * vec3(.03, .075, .10);
    vec3 sea = refl * F + body * (1. - F);
    // the glints: the facets turned just so, here and there on the waves (the sea's plane under the eye)
    vec2 q = d.xz / dep * 3. + ATM_SUNC.w * vec2(.05, .09);
    float s = rk_anoise(q) * .5 + rk_anoise(q * 2.7 + 3.1) * .5;
    float spark = .15 + 3.4 * pow(s, 4.);
    float m = mix(.07, .16, ATM_SUNP.w);
    sea += (rk_glitter(d, ATM_SUN.xyz, ATM_SUNC.rgb, m) * ATM_SUN.w + rk_glitter(d, ATM_MOON.xyz, ATM_MOONC.rgb, m) * ATM_MOON.w) * spark;
    return sea * mix(1., det, .55);
}
// the sea's own detail where the game drew it (its moving layers): the picture over the picture blurred
float rk_atm_detail(vec3 c, vec3 blur) {
    const vec3 Y = vec3(.2126, .7152, .0722);
    return clamp(dot(c, Y) / max(dot(blur, Y), 1e-4), .75, 1.3);
}
vec3 rk_atm_shoulder(vec3 c) { return mix(c, .8 + .2 * (1. - exp(-(c - .8) * 5.)), step(.8, c)); }
// A sky pixel: c0 the dome as the game drew it (sRGB), d the look (world, unit), det the sea's detail. sRGB out.
vec3 rk_atm_sky(vec3 c0, vec3 d, float det) {
    vec3 P = rk_dec(c0);
    float el = -d.y;
    float land = rk_atm_land(d);
    float a = 0.;
    vec3 col;
    if (el > 0.) {
        a = rk_cloud_a(P, rk_atm_photo(d).rgb);
        float sd = degrees(acos(clamp(dot(d, ATM_PSUN.xyz), -1., 1.)));
        a *= smoothstep(6., 14., sd) * mix(smoothstep(.3, 2.5, degrees(el)), 1., land);
        vec3 sky = rk_atmo(d) + rk_atm_lights(d) + rk_atm_stars(d);
        col = mix(sky, mix(P * rk_cloud_ratio(d), P * ATM_LANDR.rgb, land), a);
        if (ATM_ON.z > 0.) {
            float n;
            vec3 deck = rk_deck(d, n);
            col = mix(col, deck, clamp(ATM_ON.z * (1.25 - .5 * n), 0., 1.) * (1. - land * a * .5));   // (the far hills in the mist)
        }
    } else {
        col = mix(rk_atm_sea(d, det), P * ATM_LANDR.rgb, land);
    }
    // the town's lights on the air over it (more on a low cloud), and on the sea near the horizon
    col += vec3(1., .52, .22) * ATM_AMBP.w * exp(-abs(el) * (el > 0. ? 9. : 30.)) * (.35 + .65 * ATM_ON.z) * (.25 + .75 * rk_atm_land_az(d));
    return mix(rk_enc(max(rk_atm_shoulder(col), vec3(0.))), c0, ATM_ON.y);
}
// The haze's colours (the photograph blurred, linear) as the air is now, toward d (linear out).
vec3 rk_atm_haze(vec3 Pb, vec3 d) {
    vec3 dd = normalize(vec3(d.x, min(d.y, -.017), d.z));
    vec3 ratio = mix(clamp(rk_atmo(dd) / max(rk_atmo_p(dd), vec3(1e-6)), 0., 8.), ATM_LANDR.rgb, rk_atm_land(d));
    float n;
    vec3 c = mix(Pb * ratio, rk_deck(dd, n) * .85, ATM_ON.z * .9);
    return mix(c, Pb, ATM_ON.y);
}
)GLSL";
}
