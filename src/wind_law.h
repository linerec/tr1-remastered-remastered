// The gusts: one law for everything the wind moves. Fronts thirty to ninety metres apart run with the wind, faster than it, and die down between.
#pragma once
// p: metres along the ground; way: whither it blows (unit); hard: 0..1.6; t: seconds. 0 a lull, 1 the front of a gust.
#define WIND_LAW R"GLSL(
float gust_wave(float x) { x = fract(x); return smoothstep(0., .16, x) * (1. - smoothstep(.16, .92, x)); }
float gust(vec2 p, vec2 way, float hard, float t) {
    float along = dot(p, way), across = dot(p, vec2(-way.y, way.x)), run = t * (4. + 13. * hard);
    float bend = 9. * sin(across * .041 + t * .07) + 5. * sin(across * .113 - t * .11);
    float a = gust_wave((along + bend - run) / 87.), b = gust_wave((along * .93 - bend * 1.3 - run * 1.17 + 31.) / 41.);
    float breath = .5 + .5 * sin(t * .13 + sin(t * .047) * 2.);
    return clamp((a * .72 + b * .42) * (.62 + .5 * breath), 0., 1.);
}
)GLSL"
