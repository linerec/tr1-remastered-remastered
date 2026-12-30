// Two complete instants, each at cell centres. Outside the field return
// zero weight so the little cove and all other coasts stay on the old sea.
R"GLSL(
layout(binding=89) uniform sampler2DArray tSwash;
layout(binding=90) uniform sampler2DArray tSpume;
vec4 swashPair(sampler2DArray field,vec2 uv,float phase) {
    return mix(textureLod(field,vec3(uv,0.),0.),textureLod(field,vec3(uv,1.),0.),phase-3.);
}
vec2 swashUV(vec2 p) { return vec2((p.x-SWASH_WEST)*434./36864.,p.y*434./106496.); }     // its corner goes out with the tide
vec4 swashSkin(vec2 uv,float phase) {
    if (phase<2.5 || any(greaterThan(abs(uv-.5),vec2(.5)))) return vec4(0.);
    vec4 a=swashPair(tSpume,uv,phase);
    a.w=smoothstep(0.,1.,a.w);
    return a;
}
vec4 swashWater(vec2 uv,float phase) {
    return swashPair(tSwash,uv,phase)*vec4(10.,12.,65535./5400.,65535./5400.)-vec4(0.,5.,32768./5400.,32768./5400.);
}
)GLSL"
