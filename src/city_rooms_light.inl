// GLSL, a part of surface in city_shaders.h: the light in rooms one can go into (rooms.trr, city_rooms_gl.cpp) for
// whatever is drawn there, people and machines as well, and what falls out of their windows into the street.
R"GLSL(
struct Room {
    vec4 o;             // its corner stone in city units; how far the lamps are up
    vec4 a;             // the way of its x (x z); layer of its light; steam and smoke
    vec4 lo, hi;        // its air in metres; first slice in the volume; what is spilt into the street, or below 0 for how long nobody has swept here
    vec4 dims;          // nodes; first pane
    vec4 more;          // panes; gain of the day; the height the round picture was taken from; eight sides: how far they are from the middle
    vec4 cut;           // a house on a corner: its other street begins where x and z along this reach the third; 1 if there is one
};
struct Opening { vec4 o, u, v; };        // corner, and what gets through; along it; up it; bars across and up in v.w
layout(std140, binding=11) uniform Rooms { ivec4 rooms_n; Room rooms[8]; Opening opening[150]; vec4 cab[2], arcLight[2], railAir; };      // kAir of city_gl.cpp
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
    if (rooms[i].more.y < 0.) return vec3(-rooms[i].more.y); // unswitched lamps below
    vec3 c = mix(vec3(.40,.47,.56),vec3(.030,.040,.068),F.hour.x);
    c = mix(c,vec3(.36,.38,.41)*(1.-F.hour.x)+vec3(.03,.04,.06)*F.hour.x,grey()*.8);
    c += vec3(.34,.13,.03)*F.hour.y*(1.-grey());
    return mix(c,F.fill.rgb,F.disc.w)*rooms[i].more.y;
}
// The k-th room to ask who one is in: the inside of a train's car comes first (rooms_n.z), it stands in the air of a station.
int first_room() { return rooms_n.z > 0 ? -1 : 0; }
int room_no(int k) { return k < 0 ? rooms_n.z-1 : k; }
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
// Under the town there is no street outside a room, only the next passage: whoever stands in none is in the air of the nearest.
int nearest_room(vec3 p, out vec3 q) {
    int best = -1;
    float least = 1e9;
    q = vec3(0.);
    for (int i=0;i<rooms_n.x && rooms_n.y>0;++i) {
        vec3 a = room_at(i,p), b = clamp(a,rooms[i].lo.xyz,rooms[i].hi.xyz);
        float d = distance(a,b);
        if (d < least) { least = d; best = i; q = b; }
    }
    return best;
}
vec3 room_shine(int i, vec3 q, vec3 r, float rough) {      // the round picture, seen from where one stands
    vec3 lo = rooms[i].lo.xyz-.06, hi = rooms[i].hi.xyz+.06, inv = 1./(r+vec3(equal(r,vec3(0.)))*1e-5);
    vec3 t = max((hi-q)*inv,(lo-q)*inv);
    vec3 d = q+r*min(t.x,min(t.y,t.z))-vec3(0.,rooms[i].more.z,(lo.z+hi.z)*.5);
    float lod = clamp(sqrt(rough)*5.4-.4,0.,4.), k = rooms[i].a.z*2.;
    return textureLod(tRound,vec4(d,k),lod).rgb*rooms[i].o.w+textureLod(tRound,vec4(d,k+1.),lod).rgb*room_sky(i);
}
// Rooms that were shut decades ago: paint has faded, soot lies on everything, more of it on what looks up and in long runs down the walls.
float shut(int i) { return max(0.,-rooms[i].hi.w); }
void unswept(int i, vec3 q, vec3 n, float much, inout Surf s) {
    float l = dot(s.c,vec3(.30,.59,.11)), up = max(0.,n.y), side = abs(n.x) > abs(n.z) ? q.z : q.x;
    float a = noise(q.xy*1.1+q.zz*1.3), b = noise(q.xz*.31+q.yy*.37+3.), c = noise(q.xy*6.3+q.zz*5.1), run = noise(vec2(side*4.7,q.y*.33+b*2.));
    s.c = mix(l*vec3(1.05,1.,.91),s.c,1.-.45*much);
    s.c *= 1.-much*(1.-up)*.55*smoothstep(.48,.80,.7*run+.3*b);
    float lies = much*clamp(.10+.42*smoothstep(.38,.72,.62*a+.38*c)+.22*up*b,0.,.7);
    s.c = mix(s.c,vec3(.046,.041,.034)*(1.+.7*up*c),lies);
    s.rough = mix(s.rough,max(s.rough,.72),lies);
    s.metal *= 1.-.6*lies;
}
// The air down there is never clear: each lamp has a ball of light about it, and a grating a shaft under it.
vec3 room_haze(int i, vec3 q) {
    vec3 s = vec3(textureSize(tAir,0)), d = rooms[i].dims.xyz;
    vec3 t = clamp((q-rooms[i].lo.xyz)/(rooms[i].hi.xyz-rooms[i].lo.xyz),0.,1.)*(d-1.)+.5;
    t.z += rooms[i].lo.w;
    return texture(tAir,t/s).rgb*rooms[i].o.w+texture(tAir,(t+vec3(24.,0.,0.))/s).rgb*room_sky(i);
}
vec3 stale(int i, vec3 q, vec3 c) {
    vec3 from = room_at(i,F.cam.xyz), way = q-from;
    float far = length(way), thick = .0085*shut(i), part = min(far,60.)/8.;
    way *= part/max(far,.01);
    vec3 air = vec3(0.);
    float clear_ = 1.;
    for (int k=0;k<8;++k) {
        vec3 p = from+way*(float(k)+.5);
        float dense = thick*(.65+.7*noise(p.xz*.22+p.yy*.31+F.cam.w*.03));
        vec3 l = room_haze(i,p);
        float m = dot(l,vec3(.33));
        air += mix(vec3(m),l,.85)*min(m*m*1.1,1.5)*dense*part*clear_;             // dark air stays clear: only near a lamp one sees it
        clear_ *= exp(-dense*part);
    }
    return c*clear_+air;
}
// Beside a lamp a wall is bright, not white: what is over the knee is folded under one, all colours alike, paler as it rises.
vec3 room_knee(vec3 e) {
    float m = max(e.r,max(e.g,e.b)), k = .52;
    if (m <= k) return e;
    float over = 1.-exp(-(m-k)/.75);
    return mix(e*((k+.42*over)/m),vec3(k+.42*over),.22*over);
}
// cut.w: above 0 a corner cut by the street, below 0 the number of water boxes. At 0 cut.z names a station: 1 South Side, 2 Seafront.
float station(int i) { return rooms[i].cut.w == 0. ? rooms[i].cut.z : 0.; }
// Clip the sight line to each basin in its own axes. A flooded passage
// seen through a dry arch only scatters light on the wet part of the ray.
vec3 immersed(int i, vec3 q, vec3 c) {
    if (rooms[i].cut.w>=0.) return c;
    vec3 eye = room_at(i,F.cam.xyz);
    float path = 0., depth = -1.;
    for (int k=0;k<int(-rooms[i].cut.w);++k) {
        Opening w = opening[int(rooms[i].cut.z)+k];
        vec2 u = w.u.xz, v = w.v.xz;
        vec3 extent = vec3(length(u),w.o.y-w.o.w,length(v));
        u /= extent.x; v /= extent.z;
        vec3 a = vec3(dot(q.xz-w.o.xz,u),w.o.y-q.y,dot(q.xz-w.o.xz,v));
        vec3 b = vec3(dot(eye.xz-w.o.xz,u),w.o.y-eye.y,dot(eye.xz-w.o.xz,v));
        vec3 d = b-a;
        vec3 inv = 1./mix(d,vec3(.00001),lessThan(abs(d),vec3(.00001)));
        vec3 t = -a*inv, h = (extent-a)*inv;
        vec3 lo = min(t,h), hi = max(t,h);
        path += max(0.,min(1.,min(hi.x,min(hi.y,hi.z)))-max(0.,max(lo.x,max(lo.y,lo.z))));
        if (all(greaterThanEqual(a,vec3(0.))) && all(lessThanEqual(a,extent+.01))) depth = max(depth,a.y);
    }
    bool bath = rooms_n.w==i+1;
    if (depth>=0. && !bath) {
        vec2 p = q.xz+q.y*vec2(.37,.48);
        float t = F.cam.w;
        float net = abs(noise(p*1.83+t*.27)-noise(p.yx*1.56-t*.22));
        c *= vec3(.72,.99,1.)+vec3(.26,.64,.56)*(1.-smoothstep(0.,.065,net))*exp(-depth*.28);
    }
    float metres = min(1.,path)*distance(q,eye);
    vec3 trans = exp(-metres*vec3(.21,.093,.079));
    return mix(bath ? vec3(.017,.156,.129) : vec3(.011,.068,.078),c,trans);
}
)GLSL"
#include "charge_light.inl"
R"GLSL(
// A pair of warm beams. Closest approach of the visible viewing segment
// to the axis gives a soft shaft without marching through the air.
vec3 passing(vec3 p, vec3 n, vec3 eye, vec3 diffuse) {
    vec3 light=vec3(0.);
    for (int j=0;j<2;++j) {
        vec4 flash=arcLight[j];
        if (flash.w>0.) {
            vec3 d=flash.xyz-p;
            light+=vec3(.32,.89,2.4)*flash.w*(.16+diffuse)/(1.+.53*dot(d,d));
        }
        vec4 lamp=cab[j];
        if (lamp.w==0.) continue;
        vec3 d=p-lamp.xyz;
        float a=sign(lamp.w), x=a*d.x;
        vec2 h=vec2(d.y,abs(d.z)-.877);
        float w=.64+.235*max(0.,x);
        float cone=exp(-1.42*dot(h,h)/(w*w));
        float incidence=max(0.,dot(n,-d)/max(.2,length(d)));
        float face=cone*(.19+incidence)*5.8/(1.+.012*x*x);
        float spill=.88/(1.+.11*dot(d,d));
        float bore=smoothstep(26.,36.,abs(p.x))*.42*cone;
        float bounce=(face+bore)*smoothstep(-.3,.2,x)+spill;
        vec3 ray=p-eye;
        float t=clamp(dot(d.yz,ray.yz)/(.001+dot(ray.yz,ray.yz)),0.,1.);
        vec3 m=d-ray*t;
        float along=m.x*a, radius=.58+.174*max(0.,along);
        vec2 off=vec2(m.y,abs(m.z)-.73);
        float dust=.174*exp(-dot(off,off)/(radius*radius))*smoothstep(0.,1.3,along)*(1.-smoothstep(5.,23.,along));
        dust*=smoothstep(0.,3.,length(ray))*smoothstep(-.2,.8,(eye.x-lamp.x)*a);
        light+=vec3(1.,.777,.468)*abs(lamp.w)*(diffuse*bounce+dust);
    }
    return light;
}
// s.n in city axes. given: the light on the spot if somebody knows it better (below 0: nobody does).
vec3 indoors(int i, vec3 q, Surf s, vec3 rel, vec3 given) {
    vec3 n = room_way(i,s.n), v = normalize(-rel);
    vec3 e = room_knee(given.x >= 0. ? given : room_air(i,q,n));
    e = mix(e,vec3(dot(e,vec3(.30,.59,.11))),.15*shut(i));
    e += guard_light(F.cam.xyz+rel,s.n,F.guardAt,F.guardGlow)+shot_light(F.cam.xyz+rel,s.n);
    float through, ndl = dot(s.n,F.sun.xyz);
    if (ndl > 0. && F.sun.w > .01 && grey() < .9) {
        vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y);
        warm = mix(warm,F.disc.rgb*1.32,F.disc.w);
        e += warm*ndl*F.sun.w*(1.-grey())*1.25*room_sun(i,q,room_way(i,F.sun.xyz),rel,through);
    }
    vec3 c = s.c*(1.-s.metal)*e*s.ao;
    float fr = pow(clamp(1.-dot(v,s.n),0.,1.),5.)*(given.x >= 0. ? 1. : .35);        // the edge of a board mirrors the board beside it, not the lamp
    vec3 f0 = mix(vec3(.04),s.c,s.metal), spec = f0+(1.-f0)*fr*(1.-s.rough)*.8;
    vec3 r = reflect(-v,s.n);
    vec3 shine = room_shine(i,q,room_way(i,r),s.rough);
    // Under the town a floor shows what stands on it: the lamps, a train, whoever walks there (the last picture, keep_picture()).
    float gleam = rooms_n.y > 0 ? smoothstep(.86,.97,s.n.y)*(1.-smoothstep(.34,.66,s.rough))*(1.-smoothstep(16000.,30000.,length(rel))) : 0.;
    if (rooms[i].cut.w==0. && rooms[i].cut.x>0. && abs(q.y)<.043 && s.n.y>.86) {
        if (rooms[i].cut.x>1.5) gleam=0.;
        else {
            float wax=smoothstep(.86,.98,s.n.y)*(1.-smoothstep(.51,.87,s.rough));
            gleam=max(gleam,.86*wax);
            spec+=wax*vec3(.029,.024,.018);
            spec*=1.-.36*fr;
        }
    }
    if (gleam > 0.) {
        vec3 level = normalize(vec3(s.n.x*.30,1.,s.n.z*.30));
        vec4 g = glimpsed(rel,vec3(0.,1.,0.),reflect(-v,level),max(s.rough,.10));
        shine = mix(shine,g.rgb,g.a*gleam);
        spec *= 1.+.9*gleam;
    }
    c += shine*spec*mix(1.,.45,s.rough)*mix(s.ao,1.,.3);
    if (rooms[i].cut.w==0. && rooms[i].cut.x>0.)
        c+=passing(q,n,room_at(i,F.cam.xyz),s.c*s.ao);
    c += s.emit;
    if (F.signalCount.x>0) c += signal_light(rel,s.n,s.c);
    return immersed(i,q,shut(i) > 0. && rooms[i].more.w >= 0. ? stale(i,q,c) : c);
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
