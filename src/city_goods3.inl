// First half metre inside a glazed bay. The data file supplies a short list
// of solids for each window. Coordinates in metres from its sill.
#define CITY_GOODS3 R"GLSL(
#ifdef WINDOWS
layout(std430,binding=13) readonly buffer Sills {
    uvec4 sill[10];              // cell seed, first vec4, end, bay
    vec4 wares[];                // centre and lean, radii and gloss (-1 box), pigment
};
vec3 goods_sill(uint seed, vec2 at, vec2 span, vec2 ray, vec3 room_) {
    int i = 0;
    while (i < 10 && sill[i].x != seed) ++i;
    if (i == 10) return room_;
    uvec4 header = sill[i];
    uint bay = header.w;
    if ((bay == 7u || bay == 8u) && v_axis.x < .8) return room_;
    float bottom = bay < 6u ? .265 : bay == 8u ? .065 : .119;
    vec2 p = (at-vec2(.5,bottom))*span/434.;
    if (bay == 11u || bay == 8u) p.x += span.x*.095/434.;
    if (p.y < -.03 || (p.y > 2.21 && ray.y >= 0.)) return room_;
    float depth = .71;
    vec3 col = room_;
    for (uint j=header.y; j<header.z; j+=3u) {
        vec4 c = wares[j], h = wares[j+1u];
        vec3 o = vec3(p,0.)-c.xyz, d = vec3(ray,1.);
        o.x -= c.w*o.y;
        d.x -= c.w*d.y;
        float hit, shade, spec = 0.;
        if (h.w < 0.) {
            d = mix(vec3(.00001),d,greaterThan(abs(d),vec3(.00001)));
            vec3 a = -o/d, b = h.xyz/abs(d);
            vec3 t = a-b, f = a+b;
            hit = max(max(t.x,t.y),t.z);
            if (hit <= 0. || hit >= depth || hit > min(min(f.x,f.y),f.z)) continue;
            shade = hit == t.y ? (d.y < 0. ? 1.19 : .44) : hit == t.x ? .64 : .90;
        } else {
            o /= h.xyz; d /= h.xyz;
            float a = dot(d,d), b = dot(o,d), det = b*b-a*(dot(o,o)-1.);
            if (det < 0.) continue;
            hit = (-b-sqrt(det))/a;
            if (hit < .001 || hit >= depth) continue;
            vec3 q = o+d*hit, n = normalize(q/h.xyz);
            vec3 l = vec3(-.346,.791,-.500);
            spec = h.w*pow(max(dot(n,normalize(l-normalize(vec3(ray,1.)))),0.),32.);
            shade = (.44+.74*max(0.,dot(n,l))) * (.75+.25*smoothstep(-.96,.2,q.y));
        }
        col = wares[j+2u].rgb*shade+spec*vec3(1.,.89,.71);
        depth = hit;
    }
    if (depth >= .71) return room_;
    float grain = noise((p+ray*depth)*vec2(137.,316.));
    return col*(.84+.22*grain) * (1.-.23*depth);
}
#endif
)GLSL"
