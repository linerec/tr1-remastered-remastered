// Low water. Same phase in the ocean clipmap, the town and the drying film.
// p in city metres. x signed distance offshore, y depth, z loose bank
// (+stones, -sand), w distance to a pile, stair or hull.
R"GLSL(
layout(binding=83) uniform sampler2D tShore;
vec4 shoreAt(vec2 p) {
    vec2 uv = p*(434./524288.);
    if (any(greaterThan(abs(uv-.5),vec2(.5))) || textureSize(tShore,0).x!=2048)
        return vec4(32.,10.,0.,4.);
    vec4 c = textureLod(tShore,uv,0.);
    return c*vec4(32.,8.,2.,4.)-vec4(16.,2.,1.,0.);
}
// Home's little cove lies outside SURF. The last four corners of the
// combe in coastland.py rise one click per sector. Q bends the north end.
vec4 oceanBank(vec2 p,float available) {
    if (p.y>=0.) return available>.5 ? shoreAt(p) : vec4(32.,12.,0.,4.);
    vec2 b=p*(434./1024.)+vec2(-180.,488.);
    if (b.x<160. || b.x>179. || b.y<80. || b.y>93.) return vec4(32.,12.,0.,4.);
    float q=clamp(b.y-87.,0.,2.)+clamp(b.y-90.,0.,1.);
    float d=(b.x-168.-q)*(1024./434.);
    float sand=smoothstep(80.,81.4,b.y)*(1.-smoothstep(91.,93.,b.y));
    return vec4(d,.25*d,-sand*(1.-smoothstep(10.,17.,d)),4.);
}
float coveTide(float hour) { return .078+.073*sin(hour*1.012-.72); }   // Home's little cove has a small one of its own
float tideShare(float z) {                       // tide.h, share(): all of it off the strand, none at the harbour's mouth
    float v=z*(434./1024.),k=max(clamp((v-112.)/46.,0.,1.),clamp((-34.-v)/46.,0.,1.));
    return 1.-k*k*(3.-2.*k);
}
// Breakers come in groups. Follow the depth contours in the last few
// metres, where an incoming ridge shortens and the front steepens.
vec4 shoreWave(vec2 p,vec4 c,float t) {
    float set = .68+.23*sin(.254*t+.063*p.y)+.09*sin(.423*t-.112*p.y);
    float d = c.x+.37*sin(p.y*.72+.24*t)+.19*sin(p.x*1.63+p.y*.93-t*.38);
    float phase = d*(.74-.14*smoothstep(0.,9.,d))+t*1.16+.45*sin(.137*p.y+.39*t);
    float a = cos(phase+.39*sin(phase));
    float ridge = a*(.72+.28*a);
    float swash = smoothstep(-.66,.94,cos(phase-.37));
    float surf = smoothstep(.04,.7,abs(c.z))*(1.-smoothstep(9.,15.,c.x));
    return vec4(set,ridge,swash,surf);
}
float shoreLift(vec4 wave,float level) {
    return wave.w*(level+wave.x*(.15*wave.y+.125*wave.z));
}
vec2 ringSlope(vec2 v,float age,float speed,float strength) {
    float d=length(v), r=d-.018-speed*age;
    float envelope=max(0.,1.-age)*exp(-r*r*310.);
    return v*(strength*envelope*sin(114.*r)/max(.012,d));
}
vec3 footWater(vec2 p,vec4 foot,float t) {
    vec2 d=p-foot.xy;
    if (foot.w<=0. || dot(d,d)>2.25) return vec3(0.);
    float age=fract(1.39*t+foot.z), r=length(d);
    vec2 n=ringSlope(d,age,1.14,.12)+ringSlope(d,fract(age+.45),.84,.065);
    float splash=(1.-smoothstep(.04,.19,abs(r-.11-.10*age)))*max(0.,1.-age*2.3);
    return vec3(n,.87*splash)*foot.w;
}
)GLSL"
