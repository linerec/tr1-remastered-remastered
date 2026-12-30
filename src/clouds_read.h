// How everybody reads the clouds (clouds.h): the finish, the sea, the wet streets; and their shadows, the land. d: the sky's direction
// (world, y down); rgb their light, already behind the air before them, a how much of the sky they hide.
#pragma once
#define CLOUDS_READ R"GLSL(
uniform sampler2D uCloudA, uCloudB, uCloudShade;
uniform sampler3D uCloudBeams;
uniform vec4 uCloudSet[8];    // [0] x there, y from A to B, z their height over the eye (m), w what they leave of the sun where she stands; [1],[2] moved since A, B were drawn (m, y up); [3] shadows: corner (m), 1/width, strength; [4] toward the sun over its height, z their base over the sea
                              // [5] toward the sun (y up), w what they leave of it on the whole; [6] its light in the beams; [7] x the haze's thickness (1/m), y how high it reaches, z how much brighter the sky's own light is under broken cloud, w how much of the day's light the sun is
vec2 rk_cloud_uv(vec3 d) {
    float el = asin(clamp(-d.y, -1., 1.));
    return vec2(atan(d.x, d.z) * .15915494, sqrt(clamp((el + .0349066) / 1.6057029, 0., 1.)));
}
vec4 rk_cloud_one(sampler2D s, vec3 d, vec3 moved, float lod) {
    float b = max(-d.y, -.01), a = 1. / 12742000.;
    float t = 2. * uCloudSet[0].z / (b + sqrt(b * b + 4. * a * uCloudSet[0].z));
    vec3 q = vec3(d.x, -d.y, d.z) * t + moved;
    return textureLod(s, rk_cloud_uv(vec3(q.x, -q.y, q.z) / length(q)), lod);
}
vec4 rk_clouds_at(vec3 d, float lod) {
    if (uCloudSet[0].x < .5) return vec4(0.);
    float k = uCloudSet[0].y;
    vec4 a = k < 1. ? rk_cloud_one(uCloudA, d, uCloudSet[1].xyz, lod) : vec4(0.), b = k > 0. ? rk_cloud_one(uCloudB, d, uCloudSet[2].xyz, lod) : vec4(0.);
    return mix(a, b, k);
}
// What the clouds leave of the sun at a place (m, y up, from the town's corner).
float rk_cloud_shade(vec3 p) {
    if (uCloudSet[0].x < .5) return 1.;
    vec2 at = (p.xz - uCloudSet[4].xy * p.y - uCloudSet[3].xy) * uCloudSet[3].z;
    vec2 e = abs(at - .5);
    return mix(1., textureLod(uCloudShade, at, 0.).r, uCloudSet[3].w * (1. - smoothstep(.42, .5, max(e.x, e.y))));
}
// What a painter that knows nothing of clouds has laid down, put right: here is what it was lit with.
float rk_cloud_patch(vec3 p, float here) { return uCloudSet[0].x < .5 ? 1. : mix(1., (.40 + .60 * rk_cloud_shade(p)) / (.40 + .60 * here), uCloudSet[7].w); }
// The sky's light on the ground: white clouds in the sun send down more of it than the blue.
float rk_cloud_sky() { return uCloudSet[0].x < .5 ? 1. : uCloudSet[7].z; }
// Sunbeams: how much more or less of the damp air along a look (unit, y up) is lit than on the whole, through the gaps of the same clouds,
// as far as it goes (m). Mean zero: between the beams the air is darker. w: how much of it is lit at all against the whole.
vec4 rk_beams(vec3 ray, float far) {
    if (uCloudSet[0].x < .5 || uCloudSet[6].x + uCloudSet[6].y <= 0.) return vec4(0., 0., 0., 1.);
    float el = asin(clamp(ray.y, -1., 1.)) * .63661977, c = dot(ray, uCloudSet[5].xyz);
    vec2 b = textureLod(uCloudBeams, vec3(atan(ray.x, ray.z) * .15915494, .5 + .5 * sign(el) * sqrt(abs(el)), sqrt(min(far, 32000.) / 32000.)), 0.).rg;
    float g = .72, w = 1. + g * g - 2. * g * c, ph = .0795775 * ((1. - g * g) / (w * sqrt(w)) * .62 + .55);
    return vec4(uCloudSet[6].rgb * (b.r * min(ph, .5)), clamp(b.g, 0., 1.));
}
vec3 rk_beam_on(vec3 c, vec3 beam) {                     // the light ones add their own colour, the dark ones only dim
    const vec3 y = vec3(.2126, .7152, .0722);
    float k = max(dot(beam, y), 0.); beam /= 1. + .9 * k + 3.4 * k * k;              // close to the sun they would burn the sky white and leave a black hole behind the smallest cloud
    c *= max(1. + dot(min(beam, vec3(0.)), y) / max(dot(c, y), 1e-4), .5);
    return c + max(beam, vec3(0.)) * (1. - .72 * smoothstep(.16, .85, dot(c, y)));     // before a bright sky a lit sheet of air hardly shows
}
)GLSL"
