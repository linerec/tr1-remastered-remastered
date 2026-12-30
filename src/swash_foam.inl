R"GLSL(
// Foam is a net that thins (froth.h): a cover of a third shows a third of it, walls between bubbles last. The current carries it: two
// short traces of the flow, each without weight in the moment it starts anew.
layout(binding=127) uniform sampler2D tFroth;
float frothNet(vec2 p,float cover) {
    vec2 q=p*vec2(.33,.41);
    float lod=log2(max(max(length(dFdx(q)),length(dFdy(q)))*512.,1e-4));
    float soft=mix(.11,1.,smoothstep(.5,5.,lod));
    float v=texture(tFroth,q).r*.76+texture(tFroth,q.yx*3.7+.37).r*.24;
    return clamp((v+cover*(1.+soft)-1.)/soft,0.,1.);
}
float frothCarried(vec2 p,vec2 v,float t,float cover) {
    float a=fract(t*.45), b=fract(a+.5);
    return mix(frothNet(p-(a-.5)*v*2.2,cover),frothNet(p+vec2(1.7,.6)-(b-.5)*v*2.2,cover),abs(2.*a-1.));
}
float swashNet(vec2 p,vec4 water,float foam,float t,float fine) {
    float patchy=SHORE_NOISE(p*vec2(.31,.47))*.62+SHORE_NOISE(p*1.13+4.)*.38;
    float cover=clamp(1.18*foam*(.42+1.05*patchy),0.,1.);
    // where the water ends it pushes its foam before it: a lip as wide as a hand, here thicker, there gone
    float lip=(1.-smoothstep(.004,.017,water.x))*smoothstep(.0015,.004,water.x)*smoothstep(.02,.22,foam+.10*length(water.zw))*smoothstep(.22,.75,SHORE_NOISE(p*2.1+vec2(0.,t*.13)));
    cover=max(cover,.94*lip);
    return cover<.004 ? 0. : min(.97,frothCarried(p,water.zw,t,cover));
}
)GLSL"
