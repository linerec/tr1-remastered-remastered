// The light on skin, shared by the people of the town and the game's actors.
R"GLSL(
vec3 city_warm(float amber) {
    return mix(mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),amber),F.disc.rgb*1.32,F.disc.w);
}
vec3 city_sky() {
    float day_s = (1.-F.hour.x)*(1.-.82*F.hour.y)*(1.-grey());
    vec3 sky = mix(mix(vec3(.33,.40,.50),vec3(.36,.47,.65),day_s),vec3(.030,.040,.068),F.hour.x);
    sky = mix(sky,vec3(.30,.32,.35)*(1.-F.hour.x)+vec3(.03,.04,.06)*F.hour.x,grey());
    return mix(mix(sky,F.fill.rgb,F.disc.w),F.fog.rgb*.82,F.bank.z);
}
vec3 city_ground() {
    float day_g = (1.-F.hour.x)*(1.-.82*F.hour.y)*(1.-.85*grey())*F.sun.w;
    vec3 ground = mix(mix(vec3(.15,.14,.125),vec3(.28,.23,.165),day_g),vec3(.010,.011,.015),F.hour.x);
    return mix(mix(ground,F.fill.rgb*.35,F.disc.w),F.fog.rgb*.36,F.bank.z);
}
vec3 city_wrap(float ndl, float soft) {
    return max(vec3(0.),(vec3(mix(ndl,soft,.8),mix(ndl,soft,.4),ndl)+vec3(.15,.08,.05))/vec3(1.15,1.08,1.05));
}
vec3 city_fill(float up, float open_, vec3 deep, vec3 sky, vec3 ground) {
    vec3 amb = mix(ground,sky,.5+.5*up)*(.22+.86*open_*deep)*mix(vec3(.6),vec3(1.),deep);
    amb += ground*.9*(1.-open_)*deep*(1.-F.hour.x);
    // When the sun is low most light comes from low in the sky, and a face stands upright in it; at night from what the
    // town throws up.
    amb += (vec3(.20,.165,.15)*(1.-F.disc.w)*F.hour.y*(1.-grey())+vec3(.020,.016,.013)*F.hour.x)*(1.-.6*abs(up))*(.35+.65*open_)*deep;
    return amb;
}
)GLSL"
