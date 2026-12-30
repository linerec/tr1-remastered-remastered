R"GLSL(
uniform int uHalogen;
// The reflector throws a white centre six degrees either side of the
// axis and a softer rim. The old broad pool stays at walking distance.
float torch_hot(float ca, float metres) {
    if (uHalogen==0) return 0.;
    float core = exp2(-145.*max(0.,1.-ca))*smoothstep(.957,.98,ca);
    return core*(1.-smoothstep(38.,45.,metres))/(1.+metres*metres*.0022);
}
)GLSL"
