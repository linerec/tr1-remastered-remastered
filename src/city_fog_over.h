#pragma once
// uFogLight, uFogFar: the small picture. d: how far off that is which stands in this point of the large one.
#define CITY_FOG_OVER R"GLSL(
vec4 fog_over(vec2 uv, float d) {
    vec2 size = vec2(textureSize(uFogLight,0)), q = uv*size-.5, f = fract(q);
    ivec2 b = ivec2(floor(q)), most = ivec2(size)-1;
    vec4 sum = vec4(0.);
    float all = 0.;
    for (int i=0;i<4;++i) {
        ivec2 o = ivec2(i&1,i>>1), p = clamp(b+o,ivec2(0),most);
        float e = texelFetch(uFogFar,p,0).r, w = (o.x == 1 ? f.x : 1.-f.x)*(o.y == 1 ? f.y : 1.-f.y)+.004;
        w /= 1.+pow(abs(e-d)/(.06*min(e,d)+60.),2.);
        sum += w*texelFetch(uFogLight,p,0); all += w;
    }
    return sum/all;
}
)GLSL"
