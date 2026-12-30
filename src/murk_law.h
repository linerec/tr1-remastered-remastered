// What a metre of the sea round Kingsmere takes from the light, and the light it gives back itself: one law for the water one looks through
// (murk_shaders.h) and for its surface seen from beneath (home_ocean_glsl.h). Looks with y up; colours linear, the sky's own.
#pragma once
#define MURK_LAW R"GLSL(
vec3 murkPer(float storm) { return mix(vec3(.225,.086,.096),vec3(.62,.43,.50),storm); }
vec3 murkDown(float deep, float storm) { return exp(-max(deep,0.)*mix(vec3(.21,.052,.066),vec3(.46,.26,.34),storm)); }
// the way to the sun, bent at the surface
vec3 murkSun(vec3 s) { vec2 a=s.xz/1.333; return vec3(a.x,sqrt(max(1.-dot(a,a),.05)),a.y); }
vec3 murkFall(vec3 amb, vec3 sun, float high, vec3 moon) { return amb*.80+sun*.092*max(0.,high)+moon*.030; }
vec3 murkGlow(vec3 w, vec3 sw, vec3 fall, float sunny, float deep, float storm) {
    vec3 hue=mix(vec3(.050,.350,.285),vec3(.20,.30,.215),storm);
    float to=max(0.,dot(w,sw)), up=mix(.17,.76,smoothstep(-1.,.10,w.y))+.88*smoothstep(-.02,1.,w.y);
    return fall*hue*(up+sunny*(.62*pow(to,3.)+1.15*pow(to,14.)))*murkDown(deep,storm);
}
)GLSL"
