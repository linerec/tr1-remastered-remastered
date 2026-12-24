// GLSL, a part of surface in city_shaders.h: the light in rooms one can go into (rooms.trr, city_rooms_gl.cpp) for
// whatever is drawn there, people and machines as well, and what falls out of their windows into the street.
R"GLSL(
struct Room {
    vec4 o;             // its corner stone in city units; how far the lamps are up
    vec4 a;             // the way of its x (x z); layer of its light; steam and smoke
    vec4 lo, hi;        // its air in metres; first slice in the volume; what is spilt into the street
    vec4 dims;          // nodes; first pane
    vec4 more;          // panes; gain of the day; the height the round picture was taken from; eight sides: how far they are from the middle
    vec4 cut;           // a house on a corner: its other street begins where x and z along this reach the third; 1 if there is one
};
struct Opening { vec4 o, u, v; };        // corner, and what gets through; along it; up it; bars across and up in v.w
layout(std140, binding=11) uniform Rooms { ivec4 rooms_n; Room rooms[8]; Opening opening[151]; };      // kAir of city_gl.cpp
layout(binding=64) uniform sampler3D tAir;             // three slabs side by side: lamps, sky, how both lean
layout(binding=65) uniform samplerCubeArray tRound;    // what polish mirrors: by lamplight, by day
const float RM = 434.;

vec3 room_at(int i, vec3 p) {
    vec3 d = (p-rooms[i].o.xyz)/RM;
    vec2 a = rooms[i].a.xy;
    return vec3(dot(d.xz,a),d.y,a.y*d.x-a.x*d.z);
}
vec3 room_way(int i, vec3 d) { vec2 a = rooms[i].a.xy; return vec3(dot(d.xz,a),d.y,a.y*d.x-a.x*d.z); }
vec3 room_out(int i, vec3 d) { vec2 a = rooms[i].a.xy; return vec3(a.x*d.x+a.y*d.z,d.y,a.y*d.x-a.x*d.z); }
bool past_cut(int i, vec3 q, float by) { return rooms[i].cut.w > 0. && dot(q.xz,rooms[i].cut.xy) > rooms[i].cut.z+by; }
bool in_room(int i, vec3 q) { return !past_cut(i,q,.12) && (rooms[i].more.w <= 0. || (abs(q.x)+abs(q.z-.5*(rooms[i].lo.z+rooms[i].hi.z)))*.70711 < rooms[i].more.w+.12) && all(greaterThan(q,rooms[i].lo.xyz-.12)) && all(lessThan(q,rooms[i].hi.xyz+vec3(.12,.25,.08))); }
vec3 room_sky(int i) {                   // the sky as a room knows it: eyes have got used to the dark
    vec3 c = mix(vec3(.40,.47,.56),vec3(.030,.040,.068),F.hour.x);
    c = mix(c,vec3(.36,.38,.41)*(1.-F.hour.x)+vec3(.03,.04,.06)*F.hour.x,grey()*.8);
    c += vec3(.34,.13,.03)*F.hour.y*(1.-grey());
    return c*rooms[i].more.y;
}
// Light from everywhere at a point of the room, for a surface that looks along n (both in the room's axes).
vec3 room_air(int i, vec3 q, vec3 n) {
    vec3 s = vec3(textureSize(tAir,0)), d = rooms[i].dims.xyz;
    vec3 t = clamp((q-rooms[i].lo.xyz)/(rooms[i].hi.xyz-rooms[i].lo.xyz),0.,1.)*(d-1.)+.5;
    t.z += rooms[i].lo.w;
    vec4 l = texture(tAir,t/s), k = texture(tAir,(t+vec3(24.,0.,0.))/s), m = texture(tAir,(t+vec3(48.,0.,0.))/s);
    vec3 e = l.rgb*max(0.,1.+dot(vec3(l.a,m.xy),n)*1.35)*rooms[i].o.w;
    return e+k.rgb*max(0.,1.+dot(vec3(k.a,m.zw),n)*1.35)*room_sky(i);
}
// The sun through the windows: where its ray leaves the room, and whether it comes that far down the street.
float room_sun(int i, vec3 q, vec3 l, vec3 rel, out float through) {
    through = 0.;
    int a = int(rooms[i].dims.w), n = int(rooms[i].more.x);
    for (int k=a;k<a+n;++k) {
        Opening w = opening[k];
        vec3 m = cross(w.u.xyz,w.v.xyz);
        float d = dot(m,l);
        if (d <= 0.) continue;
        float t = dot(w.o.xyz-q,m)/d;
        if (t <= 0.) continue;
        vec3 h = q+l*t-w.o.xyz;
        vec2 x = vec2(dot(h,w.u.xyz)/dot(w.u.xyz,w.u.xyz),dot(h,w.v.xyz)/dot(w.v.xyz,w.v.xyz));
        vec2 e = min(x,1.-x), soft = vec2(.004+t*.0045)/vec2(length(w.u.xyz),length(w.v.xyz));
        if (min(e.x,e.y) < -max(soft.x,soft.y)) continue;
        float c = smoothstep(-soft.x,soft.x,e.x)*smoothstep(-soft.y,soft.y,e.y)*w.o.w;
        vec2 bars = vec2(mod(w.v.w,64.),floor(w.v.w/64.));                 // the shadow of the glazing bars
        vec2 g = abs(fract(x*max(bars,1.)+.5)-.5)/max(bars,1.)*vec2(length(w.u.xyz),length(w.v.xyz)), wide = soft*vec2(length(w.u.xyz),length(w.v.xyz));
        c *= bars.x > 1. ? .35+.65*smoothstep(.016-wide.x,.016+wide.x,g.x) : 1.;
        c *= bars.y > 1. ? .35+.65*smoothstep(.016-wide.y,.016+wide.y,g.y) : 1.;
        if (c <= 0.) continue;
        return c*sunlight(rel+F.sun.xyz*(t+.35)*RM,F.sun.xyz);
    }
    return 0.;
}
vec3 room_shine(int i, vec3 q, vec3 r, float rough) {      // the round picture, seen from where one stands
    vec3 lo = rooms[i].lo.xyz-.06, hi = rooms[i].hi.xyz+.06, inv = 1./(r+vec3(equal(r,vec3(0.)))*1e-5);
    vec3 t = max((hi-q)*inv,(lo-q)*inv);
    vec3 d = q+r*min(t.x,min(t.y,t.z))-vec3(0.,rooms[i].more.z,(lo.z+hi.z)*.5);
    float lod = clamp(sqrt(rough)*5.4-.4,0.,4.), k = rooms[i].a.z*2.;
    return textureLod(tRound,vec4(d,k),lod).rgb*rooms[i].o.w+textureLod(tRound,vec4(d,k+1.),lod).rgb*room_sky(i);
}
// Beside a lamp a wall is bright, not white: what is over the knee is folded under one, all colours alike, paler as it rises.
vec3 room_knee(vec3 e) {
    float m = max(e.r,max(e.g,e.b)), k = .52;
    if (m <= k) return e;
    float over = 1.-exp(-(m-k)/.75);
    return mix(e*((k+.42*over)/m),vec3(k+.42*over),.22*over);
}
// s.n in city axes. given: the light on the spot if somebody knows it better (below 0: nobody does).
vec3 indoors(int i, vec3 q, Surf s, vec3 rel, vec3 given) {
    vec3 n = room_way(i,s.n), v = normalize(-rel);
    vec3 e = room_knee(given.x >= 0. ? given : room_air(i,q,n));
    float through, ndl = dot(s.n,F.sun.xyz);
    if (ndl > 0. && F.sun.w > .01 && grey() < .9) {
        vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y);
        e += warm*ndl*F.sun.w*(1.-grey())*1.25*room_sun(i,q,room_way(i,F.sun.xyz),rel,through);
    }
    vec3 c = s.c*(1.-s.metal)*e*s.ao;
    float fr = pow(clamp(1.-dot(v,s.n),0.,1.),5.)*(given.x >= 0. ? 1. : .35);        // the edge of a board mirrors the board beside it, not the lamp
    vec3 f0 = mix(vec3(.04),s.c,s.metal), spec = f0+(1.-f0)*fr*(1.-s.rough)*.8;
    vec3 r = reflect(-v,s.n);
    c += room_shine(i,q,room_way(i,r),s.rough)*spec*mix(1.,.45,s.rough)*mix(s.ao,1.,.3);
    return c+s.emit;
}
// Out of doors: the lit windows and the open door as sheets of light.
vec3 spill(int i, vec3 q, vec3 n) {
    float glow = rooms[i].hi.w*rooms[i].o.w;
    if (glow <= .001 || q.z < -.06 && !past_cut(i,q,.06) || q.z > 13. || abs(q.x) > 13. || q.y > 7.) return vec3(0.);
    vec3 m = room_way(i,n);
    int a = int(rooms[i].dims.w), k1 = a+int(rooms[i].more.x);
    float e = 0.;
    for (int k=a;k<k1;++k) {
        Opening w = opening[k];
        vec3 u = w.u.xyz, up = w.v.xyz, N = cross(u,up), d = w.o.xyz+.5*(u+up)-q;
        // nearest part of the sheet: the light keeps the window's shape close by
        float x = clamp(dot(q-w.o.xyz,u)/dot(u,u),.15,.85), y = clamp(dot(q-w.o.xyz,up)/dot(up,up),.2,.8);
        vec3 g = mix(d,w.o.xyz+u*x+up*y-q,.55);
        float l2 = dot(g,g), l = sqrt(l2), area = length(N);
        float away = max(0.,-dot(N/area,g)/l);
        e += w.o.w*area*away*max(0.,dot(m,g)/l*.85+.10)/(3.1416*l2+area);
    }
    return vec3(1.,.66,.34)*e*glow*(1.-smoothstep(9.,13.,length(q.xz)));
}
)GLSL"
