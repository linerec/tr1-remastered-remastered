// The first row encloses the other actors' feet in xz. Zero w keeps the old shade, including on sets.
R"GLSL(
uniform vec4 uSoles[33];
float sole(vec3 p, vec3 a, vec3 b) {
    vec3 d = b-a;
    float t = clamp(dot(p.xz-a.xz,d.xz)/max(dot(d.xz,d.xz),1.),0.,1.);
    vec3 q = a+t*d-p;
    float lift = max(q.y,0.);
    float width = 38.+.43*lift;
    float near_ = smoothstep(-92.,-22.,q.y)*(1.-smoothstep(0.,235.,lift));
    return near_*exp(-dot(q.xz,q.xz)/(width*width))/(1.+lift*.011);
}
float under_feet(vec3 rel, vec3 n) {
    if (n.y < .4) return 1.;
    float k = 0.;
    vec2 d = rel.xz-F.body_at.xz;
    if (F.body_at.w > 0. && dot(d,d) < F.body_at.w*F.body_at.w*2.25) {
        for (int i=10;i<=16;i+=6) {
            vec4 ankle = F.body[i], toe = F.body[i+1];
            k = max(k,sole(rel,ankle.xyz-vec3(0.,52.+toe.w,0.),toe.xyz-vec3(0.,toe.w,0.)));
        }
    }
    vec4 box = uSoles[0];
    if (all(lessThan(abs(rel.xz-box.xy),vec2(box.z)))) {
        for (int i=1;i<int(box.w);i+=2) {
            vec3 a = uSoles[i].xyz;
            if (any(greaterThan(abs(a.xz-rel.xz),vec2(440.)))) continue;
            k = max(k,sole(rel,a,uSoles[i+1].xyz));
        }
    }
    return 1.-.78*k;
}
)GLSL"
