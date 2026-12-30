R"GLSL(
#ifndef GUARD_LIGHT
#define GUARD_LIGHT
vec3 guard_light(vec3 p,vec3 n,vec4 source,vec4 glow){
    if(source.w<=0.)return vec3(0.);
    vec3 d=source.xyz-p;
    float d2=dot(d,d),q=d2/(source.w*source.w);
    if(q>=1.)return vec3(0.);
    float face=max(dot(n,d*inversesqrt(d2+1.)),0.);
    vec3 core=mix(vec3(.88,.93,1.),vec3(1.,.78,.49),.38+.62*glow.y);
    vec3 hue=mix(core,vec3(.34,.65,1.),smoothstep(.015,.52,q));
    float much=(.09+face)*glow.x*(1.-q)*(1.-q)/(1.+q*3.);
    if(glow.z<=0.)return hue*(much*1.6);
    // On its own line it burns like any other lamp: amber, and far enough to walk by.
    vec3 amber=mix(vec3(1.,.70,.37),vec3(.95,.47,.18),smoothstep(.02,.5,q));
    much*=3.2;
    return amber*(much/(1.+.3*much));
}
#endif
)GLSL"
