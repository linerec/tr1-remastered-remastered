// Light that has already touched something: the sun off a brick wall onto the pavement, the sky in a narrow lane, the shop windows by night.
// GLSL for city_shaders.h (what every surface asks) and city_bounce.inl (what is worked out before the picture).
//
// The town is seen once from straight above: how high it is everywhere (tPlan), what lies on top and what colour the fronts are at
// their feet and above (tFront). In that map rays are cheap: a step is one look at the height. Two boxes of points round the camera, 1.2 and
// 4.7 m apart, each send a few rays a turn and keep the mean of what comes back and from where (four numbers a colour, a colour's own way
// only for bright and for warm against cold). A ray that meets a wall takes the light the points had there before: so light goes on and on.
#pragma once
namespace trmod { namespace city { namespace glsl {

#define CITY_HEAVENS R"GLSL(
// The sky as a mirror sees it: brighter at the rim, a sun, night and rain.
vec3 heavens(vec3 d) {
    float up = max(d.y,0.);
    vec3 day = mix(vec3(.62,.72,.84),vec3(.16,.31,.60),pow(up,.55));
    day = mix(day,vec3(.46,.48,.50),grey()*.97);
    day += vec3(.9,.42,.12)*F.hour.y*exp(-up*7.)*(1.-.88*grey());
    vec3 night = mix(vec3(.035,.045,.075),vec3(.006,.010,.022),pow(up,.5));
    vec3 sky = mix(day,night,F.hour.x);
    if (F.disc.w > 0.) {
        float side = max(0.,dot(d.xz,F.sun.xz));
        float lobe = side*side;
        sky = mix(sky,F.fill.rgb*(1.32-.48*up)+F.side.rgb*lobe*lobe*2.4,F.disc.w);
    }
    return mix(sky,F.fog.rgb,F.bank.z);
}
)GLSL"

// Wants heavens(), tShadow, lamp[] and lit[] before it.
#define CITY_FIELD R"GLSL(
layout(binding=71) uniform sampler2D tPlan;             // .5 - height / 80000
layout(binding=72) uniform sampler2DArray tFront;       // colour (its root) of: what lies on top, the fronts' feet, the fronts above; how much of it is glass
layout(binding=73) uniform sampler3D tBounce[6];        // a box of points: mean light and whether the point is in the open; whence the bright comes and how much sky; whence the warm
const vec3 BOX = vec3(96.,24.,96.);
vec3 sunny() { return mix(mix(mix(vec3(1.34,1.20,.98),vec3(1.40,1.22,.94),(1.-F.hour.x)*(1.-grey())),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey())),F.disc.rgb*1.32,F.disc.w)*F.field.y; }
float plan_at(vec2 xz) { return (.5-textureLod(tPlan,xz*F.field.x,0.).r)*80000.; }
// What the sky gives, not how it looks: cool coastal blue-grey by day (about #475464 on setts), unchanged at night/dusk/overcast.
vec3 skylight(vec3 d) {
    vec3 low = vec3(0.);
    if (F.disc.w > 0.) {
        float side = max(0.,dot(d.xz,F.sun.xz));
        low = mix(F.fill.rgb+F.side.rgb*side*side*side*side*1.8,F.fog.rgb,F.bank.z);
        if (F.disc.w >= 1.) return low;
    }
    vec3 c = heavens(d);
    float day_sky = (1.-F.hour.x)*(1.-.82*F.hour.y)*(1.-grey());
    vec3 col = mix(vec3(dot(c,vec3(.25,.55,.20))),c,mix(.55,.60,day_sky));
    col *= mix(vec3(1.),vec3(.98,1.00,1.06),day_sky*smoothstep(.04,.65,max(d.y,0.)));
    return mix(col*F.field.z,low,F.disc.w);
}
// Along a ray to the first thing that stands higher than it. first, grow: how the steps lengthen. 0: nothing met.
float field_ray(vec3 p, vec3 d, float t, float first, float grow, int steps) {
    float was = 0.;
    for (int i=0;i<steps;++i) {
        vec3 q = p+d*t;
        if (q.y > 30000. && d.y >= 0.) return 0.;
        if (q.y < plan_at(q.xz)) {
            for (int k=0;k<3;++k) { float m = .5*(was+t); vec3 o = p+d*m; if (o.y < plan_at(o.xz)) t = m; else was = m; }
            return t;
        }
        was = t; t += first+grow*t;
    }
    return 0.;
}
float field_sun(vec3 p, vec3 n) {
    if (F.sun.w <= .01) return 0.;
    float ndl = dot(n,F.sun.xyz);
    if (ndl <= 0.) return 0.;
    for (int i=0;i<3;++i) {
        vec3 q = p-F.cam.xyz+n*(i < 2 ? 160. : 300.)-F.casc[i].xyz;
        vec2 u = vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/F.casc[i].w;
        if (F.casc[i].w <= 0. || max(abs(u.x),abs(u.y)) > .97) continue;
        return ndl*F.sun.w*texture(tShadow,vec4(u*.5+.5,float(i),-dot(q,F.light[2].xyz)/F.light[0].w*.5+.5-24./F.light[0].w));
    }
    return ndl*F.sun.w;
}
vec3 field_lamps(vec3 p, vec3 n) {
    vec3 sum = vec3(0.);
    if (street_power() <= .01) return sum;
    ivec2 g = clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(127)); // JOY grid
    int at = (g.x*128+g.y)*24;
    int cnt = int(lit[at]);
    for (int i=1;i<=cnt;++i) {
        uint id = lit[at+i];
        vec4 a = lamp[2u*id], c = lamp[2u*id+1u];
        vec3 d = a.xyz-p;
        float l2 = dot(d,d), k = max(0.,1.-l2/(a.w*a.w));
        if (k <= 0.) continue;
        vec3 l = d*inversesqrt(l2+1.);
        float arch = mix(.20,1.,smoothstep(.35,-.20,l.y));
        float e = c.a < 0. ? -k*k*c.a*arch*.55/(1.+l2/(5200.*5200.)) : k*k*k*smoothstep(-.20,.42,l.y)*c.a*1.35/(1.+l2/(1180.*1180.));
        vec3 lc = (c.a > 0. && c.r > .80 && c.g > .35 && c.b < .72 && c.r > c.b * 1.35) ? mix(c.rgb,vec3(1.,.55,.19),.68) : c.rgb;
        sum += lamp_colour(lc,a.xyz,c.a,id)*e*max(dot(n,l),0.);
    }
    return sum*street_power()*2.75;
}
// Four numbers, one side: what falls on a surface that looks along n (Geomerics: no light from behind, and more of it from ahead than a straight line has).
float faced(float mean, vec3 whence, vec3 n) {
    float l = length(whence);
    if (l < 1e-5 || mean < 1e-5) return max(mean,0.);
    float k = min(l/mean,.97), q = .5+.5*dot(whence,n)/l, p = 1.+2.*k, a = (1.-k)/(1.+k);
    return mean*(a+(1.-a)*(p+1.)*pow(max(q,1e-4),p));
}
// there: how far the points know this place. open_: the share of the sky they see. And what comes from along r, with the same look into the points.
vec3 bounced(vec3 p, vec3 n, vec3 r, out float there, out float open_, out vec3 off) {
    vec3 sum = vec3(0.);
    there = 0.; open_ = 0.; off = vec3(0.);
    for (int i=0;i<2;++i) {
        float s = F.probe[i].w;
        if (s <= 0. || there > .995) break;
        vec3 q = p+n*s*(i == 0 ? .75 : .55), a = abs(q-F.probe[i].xyz)/(s*(BOX*.5-1.5));
        float in_ = 1.-smoothstep(.82,1.,max(a.x,max(a.y,a.z)));
        if (in_ <= 0.) continue;
        vec3 uvw = q/(s*BOX);
        vec4 m = i == 0 ? textureLod(tBounce[0],uvw,0.) : textureLod(tBounce[3],uvw,0.);
        float w = in_*smoothstep(.03,.22,m.a)*(1.-there);
        if (w <= 0.) continue;
        vec4 b = i == 0 ? textureLod(tBounce[1],uvw,0.) : textureLod(tBounce[4],uvw,0.), c = i == 0 ? textureLod(tBounce[2],uvw,0.) : textureLod(tBounce[5],uvw,0.);
        m.rgb /= m.a; b /= m.a; c /= m.a;
        float y = dot(m.rgb,vec3(.25,.5,.25)), g = .5*m.g-.25*(m.r+m.b);
        vec3 green = b.xyz*(g/max(y,1e-5));
        sum += w*vec3(faced(m.r,b.xyz-green+.5*c.xyz,n),faced(m.g,b.xyz+green,n),faced(m.b,b.xyz-green-.5*c.xyz,n));
        off += w*vec3(faced(m.r,b.xyz-green+.5*c.xyz,r),faced(m.g,b.xyz+green,r),faced(m.b,b.xyz-green-.5*c.xyz,r));
        open_ += w*b.w;
        there += w;
    }
    if (there > 0.) { sum /= there; open_ /= there; off /= there; }
    return sum;
}
vec3 bounced(vec3 p, vec3 n, out float there, out float open_) { vec3 off; return bounced(p,n,n,there,open_,off); }
// The picture as a film shows it: its middle as it is, deep shadows deeper, the brightest bent to white and never cut off.
vec3 developed(vec3 x) {
    const float m = .22, s0 = .532, k = 2.137;
    vec3 low = m*pow(max(x,0.)/m,vec3(F.light[2].w)), high = 1.-(1.-s0)*exp(-k*(x-s0));
    vec3 a = 1.-smoothstep(vec3(0.),vec3(m),x), c = step(vec3(s0),x);
    return low*a+x*(1.-a-c)+high*c;
}
// What a ray sees that has met something at p + d t.
vec3 field_seen(vec3 p, vec3 d, float t, out vec3 n) {
    vec3 q = p+d*t;
    float top = plan_at(q.xz);
    bool wall = top-q.y > 330.;
    n = vec3(0.,1.,0.);
    vec4 c;
    if (wall) {
        const float e = 330.;
        n = vec3(plan_at(q.xz-vec2(e,0.))-plan_at(q.xz+vec2(e,0.)),0.,plan_at(q.xz-vec2(0.,e))-plan_at(q.xz+vec2(0.,e)));
        n = dot(n,n) > 1. ? normalize(n) : -normalize(vec3(d.x,0.,d.z)+1e-4);
        if (dot(n,d) > 0.) n = -normalize(vec3(d.x,0.,d.z)+1e-4);
        q -= d*60.;
        float foot = plan_at(q.xz+n.xz*700.);
        c = textureLod(tFront,vec3((q.xz-n.xz*260.)*F.field.x,q.y-foot < 1330. ? 1. : 2.),0.);
        if (dot(c.rgb,vec3(1.)) < .02) c.rgb = vec3(.52,.49,.45);
    } else {
        c = textureLod(tFront,vec3(q.xz*F.field.x,0.),0.);
        q.y = top;
    }
    c.rgb *= c.rgb;
#ifndef WINDOWS
    if (!wall && q.y > -2540.) c.rgb = mix(c.rgb,vec3(.78,.80,.84),.92*min(1.,F.wet.z*1.4));   // under snow the ground throws back white, not the grass that lies beneath it
#endif
    float day_b = (1.-F.hour.x)*(1.-.82*F.hour.y)*(1.-.75*grey());
    if (wall && day_b > .01) {
        // Preserve a little more of a sunlit wall's own hue so opposite shaded walls pick up its colour.
        float lum_w = dot(c.rgb,vec3(.25,.55,.20));
        c.rgb = max(mix(vec3(lum_w),c.rgb,1.+.32*day_b),vec3(0.));
    }
    float there, open_;
    float sun_hit = field_sun(q,n);
    vec3 sun_b = sunny()*(1.-.85*grey())*sun_hit*(1.+.58*day_b);
    vec3 lit_ = bounced(q,n,there,open_)*there+field_lamps(q+n*40.,n)+sun_b;
    vec3 o = c.rgb*lit_;
    if (!wall && day_b > .01 && sun_hit > .02) {
        // Warm upward bounce off sunlit stone/paving onto undersides of awnings, eaves, bridges and chins.
        o *= mix(vec3(1.),vec3(1.22,1.06,.82),day_b*smoothstep(.02,.32,sun_hit));
    }
    if (wall && c.a > .01) {                                    // behind glass somebody has the light on
        bool shop = q.y-plan_at(q.xz+n.xz*700.) < 1330.;
        float h = F.hour.w < 12. ? F.hour.w+24. : F.hour.w;
        float shop_open = 1.-.85*smoothstep(18.5,22.8,h)*(1.-smoothstep(30.5,32.0,h));
        float home_late = max(1.-smoothstep(21.5,25.2,h), .06+.18*smoothstep(29.3,31.2,h));
        float on = shop ? mix(.22,1.55*shop_open+.08,display_light()) : .5*house_light()*home_late;
        o = mix(o,(shop ? vec3(.86,.62,.36) : vec3(.62,.42,.20))*on+heavens(reflect(d,n))*.10,c.a);
    }
    return o;
}
// What a smooth thing throws back at the eye.
vec3 mirrored(vec3 p, vec3 n, vec3 r) {
    vec3 q = p+n*70.;
    float t = r.y > .85 ? 0. : field_ray(q,r,60.,170.,.19,17);
    vec3 nn;
    return t > 0. ? field_seen(q,r,t,nn) : heavens(vec3(r.x,abs(r.y),r.z));
}
)GLSL"

// ---- the town from above, once
const char* const plan_fs = R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;
struct Mat_ { vec4 a; vec4 b; };
layout(std140, binding=10) uniform Mats { Mat_ material[256]; };
layout(location=0) out vec4 oTop;
void main() {
    vec4 a = material[v_mat].a, b = material[v_mat].b;
    vec3 c = b.rgb;
    uint flags = uint(b.a);
    if (F.count.w != 0u && a.x >= 0.) c *= textureLod(tColour,vec3(.5,.5,a.x),20.).rgb;
    c *= rgb8(v_tint);
    if ((flags & 8u) != 0u) c = vec3(.03,.05,.055);             // water
    oTop = vec4(sqrt(clamp(c,0.,1.)),0.);
}
)GLSL";
// Every front as a strip on that map, a metre and a half into its house, where a ray that has met it looks.
const char* const feet_vs = R"GLSL(
layout(location=0) out float v_s;
layout(location=1) flat out int v_front;
void main() {
    Facade f = facade[gl_InstanceID];
    float l = f.cw*float(dims(f).x);
    vec2 k = vec2(gl_VertexID==1||gl_VertexID==3||gl_VertexID==4 ? 1. : 0.,gl_VertexID==2||gl_VertexID==4||gl_VertexID==5 ? 1. : 0.);
    v_s = k.x*l; v_front = gl_InstanceID;
    vec3 p = f.o+along(f)*v_s+outward(f)*mix(-900.,170.,k.y);
    gl_Position = vec4(p.xz*F.field.x*2.-1.,0.,1.);
}
)GLSL";
const char* const feet_fs = R"GLSL(
layout(location=0) in float v_s;
layout(location=1) flat in int v_front;
layout(location=0) uniform int uAbove;
layout(binding=48) uniform sampler2DArray tColour;
layout(binding=52) uniform sampler2DArray tModule;
layout(binding=54) uniform sampler2DArray tModuleW;
layout(binding=71) uniform sampler2D tPlan;
struct Mat_ { vec4 a; vec4 b; };
layout(std140, binding=10) uniform Mats { Mat_ material[256]; };
layout(location=0) out vec4 oFront;
vec3 whole(uint m, vec3 tint) {
    vec4 a = material[m].a, c = vec4(1.);
    if (F.count.w != 0u && a.x >= 0.) c = textureLod(tColour,vec3(.5,.5,a.x),20.);
    return material[m].b.rgb*c.rgb*mix(vec3(1.),tint,a.x >= 0. ? c.a : 1.);
}
void main() {
    Facade f = facade[v_front];
    uvec2 d = dims(f);
    vec3 p = f.o+along(f)*v_s+outward(f)*800.;
    bool foot = f.o.y-(.5-textureLod(tPlan,p.xz*F.field.x,0.).r)*80000. < 1100.;
    int from = uAbove == 0 ? 0 : foot ? 1 : 0, to = uAbove == 0 ? 0 : min(int(d.y)-1,from+4);
    if ((uAbove == 0 && !foot) || from > to) discard;
    uint x = min(uint(v_s/f.cw),d.x-1u);
    vec3 wall = whole(f.mats&255u,rgb8(f.wall)), trim = whole((f.mats>>8)&255u,rgb8(f.trim)), sum = vec3(0.);
    float glass = 0.;
    for (int y=from;y<=to;++y) {
        uint module = cell_module(f.grid+uint(y)*d.x+x) & 0xFFFFu;
        if (module == 0xFFFFu) { sum += wall; continue; }
        vec3 at = vec3(.5,.5,float(module));
        vec4 a = textureLod(tModule,at,20.), w = textureLod(tModuleW,at,20.);
        float own = clamp(dot(w,vec4(1.)),0.,1.);
        uint sp_b = shops2_is_shop(module) ? shops2_pick_paint(f.seed, uint(y)*d.x+x, f.paint, module) : f.paint;
        sum += wall*w.x+trim*w.y+(rgb8(sp_b)*w.z+rgb8(f.frame)*w.w)*.8+a.rgb*a.rgb*max(0.,1.-own);
        glass += clamp(uAbove == 0 ? a.a*2. : a.a,0.,1.);
    }
    float n = float(to-from+1);
    oFront = vec4(sqrt(clamp(sum/n,0.,1.)),glass/n);
}
)GLSL";

// ---- the air round a lamp: what a ray of the eye gathers of its light on the way, as far as it goes (worked out, not walked)
const char* const halo_vs = R"GLSL(
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };
layout(location=0) uniform vec4 uAir;          // how much of it, how many lamps, how wide, seconds
layout(location=1) uniform vec4 uShip;         // ship lamp first, end, inner, active (1 if in port and lit)
out vec3 v_way;
flat out vec4 v_at, v_light;
void main() {
    float idx = float(gl_InstanceID);
    bool is_ship = uShip.x >= 0. && idx >= uShip.x && idx < uShip.y;
    vec4 a = lamp[2*gl_InstanceID], c = lamp[2*gl_InstanceID+1];
    // A reach that ends in .5: light without a lamp to be seen (fit_j_lamps.py), it has no glow of its own.
    bool skip = is_ship && (uShip.w < .5 || idx >= uShip.z) || fract(a.w) == .5;
    vec3 p = a.xyz-F.cam.xyz;
    float d = length(p), wide = uAir.z*clamp(sqrt(abs(c.a)),.5,1.7), near_ = 1.-smoothstep(30000.,40000.,d);
    vec2 q = vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    vec3 f = p/max(d,1.), r = normalize(cross(f,vec3(0.,1.,.001))), u = cross(r,f);
    // The rim of the ball seen from near lies outside its own width; from inside the light is all round the eye.
    // From far off a lamp is a point: a pixel or two that no distance makes smaller, only fainter. Together they are the town at night.
    bool afar = d > 40000.;
    if (afar) { float dot_ = d*(.00125*1.7321/max(abs(F.proj[1][1]),.3)); wide = max(dot_*(1.+.9*(1.-smoothstep(40000.,190000.,d))),46.); near_ = smoothstep(40000.,52000.,d)*(1./(1.+d*d*8e-13)); }
    bool inside = d < wide*1.15;
    v_way = p+(r*q.x+u*q.y)*wide*1.02*(inside ? 1. : d/sqrt(d*d-wide*wide));
    vec3 l = vec3(v_way.x,-v_way.y,v_way.z);
    if (inside) {
        float z = F.proj[2][3];
        l = F.row[0].xyz*((q.x-F.proj[2][0]*z)/F.proj[0][0])+F.row[1].xyz*((q.y-F.proj[2][1]*z)/F.proj[1][1])+F.row[2].xyz*z;
        v_way = vec3(l.x,-l.y,l.z);
    }
    v_at = vec4(p,afar ? -wide : wide);
    vec3 hcol = (c.a > 0. && c.r > .80 && c.g > .35 && c.b < .72 && c.r > c.b * 1.35) ? mix(c.rgb,vec3(1.,.55,.19),.62) : c.rgb;
    v_light = vec4(lantern(hcol,a.xyz,is_ship)*min(abs(c.a),2.2)*near_*(afar ? 3.2 : uAir.x*.85)*street_power(),d);
    gl_Position = !skip && near_ > 0. && c.a > 0. && d > 60. ? inside ? vec4(q,0.,1.) : F.proj*vec4(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l),1.) : vec4(2.,2.,2.,1.);
}
)GLSL";
const char* const halo_fs = R"GLSL(
layout(binding=82) uniform sampler2D tWasDepth;
layout(location=0) uniform vec4 uAir;
in vec3 v_way;
flat in vec4 v_at, v_light;
layout(location=0) out vec4 oColour;
void main() {
    vec3 d = normalize(v_way);
    if (v_at.w < 0.) {
        float r = length(v_at.xyz-d*dot(v_at.xyz,d))/-v_at.w, z_ = texelFetch(tWasDepth,ivec2(gl_FragCoord.xy),0).r*2.-1.;
        vec3 l_ = vec3(d.x,-d.y,d.z);
        float far_ = z_ > .9999999 ? 1e9 : F.proj[2][3]*F.proj[3][2]/(z_*F.proj[2][3]-F.proj[2][2])/max(F.proj[2][3]*dot(F.row[2].xyz,l_),.05);
        if (far_ < v_light.w*.997-300.) discard;
        oColour = vec4(v_light.rgb*exp(-3.6*r*r)*(1.-smoothstep(.75,1.,r)),0.);
        return;
    }
    float z = texelFetch(tWasDepth,ivec2(gl_FragCoord.xy),0).r*2.-1.;
    vec3 l = vec3(d.x,-d.y,d.z);
    float ahead = F.proj[2][3]*dot(F.row[2].xyz,l), end = z > .9999999 ? 1e9 : F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2])/max(ahead,.05);
    float b = dot(v_at.xyz,d), h = max(length(v_at.xyz-d*b),26.), k = clamp(1.-h*h/(v_at.w*v_at.w),0.,1.);
    float sum = (atan((min(end,b+v_at.w)-b)/h)-atan(-min(b,v_at.w)/h))/h;
    if (end < b-v_at.w) sum = 0.;
    sum *= smoothstep(b-280.,b+40.,end);
    vec3 c = v_light.rgb*max(sum,0.)*k*k*30.;
    float grain = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;
    oColour = vec4(max(c/(1.+dot(c,vec3(.33)))+grain/420.*step(.0015,c.r),0.),0.);
}
)GLSL";

// ---- falling rain and snow in world space: wind-angled, depth-tested against tWasDepth, occluded under roofs via tOver.
const char* const precip_vs = R"GLSL(
void main() {
    vec2 p = vec2((gl_VertexID&1)*4-1,(gl_VertexID>>1)*4-1);
    gl_Position = vec4(p,0.,1.);
}
)GLSL";
const char* const precip_fs = R"GLSL(
layout(binding=69) uniform sampler2D tOver;
layout(binding=82) uniform sampler2D tWasDepth;
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };
layout(std430, binding=19) readonly buffer Lit { uint lit[]; };
layout(location=0) out vec4 oColour;
float pr_rnd(vec2 p) {
    vec3 a = fract(p.xyx*vec3(.1031,.1030,.0973));
    a += dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
bool pr_covered(vec3 p) {
    if (F.over.w < .5) return false;
    vec2 uv = (p.xz-F.over.xy)*F.over.z+.5;
    if (any(greaterThan(abs(uv-.5),vec2(.49)))) return false;
    float h = (.5-textureLod(tOver,uv,0.).r)*80000.;
    return h > p.y+55.;
}
vec3 pr_lamps(vec3 p) {
    vec3 sum = vec3(0.);
    float burn = max(street_power(),F.bank.w);
    if (burn <= .05) return sum;
    ivec2 g = clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(127));
    int at = (g.x*128+g.y)*24;
    int cnt = int(lit[at]);
    for (int i=1;i<=cnt;++i) {
        uint id = lit[at+i];
        vec4 a = lamp[2u*id], c = lamp[2u*id+1u];
        if (c.a <= 0.) continue;
        vec3 d = a.xyz-p;
        float l2 = dot(d,d), k = max(0.,1.-l2/(a.w*a.w));
        if (k <= 0.) continue;
        sum += lamp_colour(c.rgb,a.xyz,c.a,id)*k*k*c.a/(1.+l2/(1500.*1500.));
    }
    return sum*burn*1.9;
}
void main() {
    float rain = F.wet.x, snow = F.breeze.y;
    if (rain <= .01 && snow <= .01) discard;
    vec2 ndc = gl_FragCoord.xy*F.port.zw*2.-1.;
    float vz = 1./F.proj[2][3];
    float vx = (ndc.x-F.proj[2][0]*vz)/F.proj[0][0];
    float vy = (ndc.y-F.proj[2][1]*vz)/F.proj[1][1];
    vec3 lv = F.row[0].xyz*vx+F.row[1].xyz*vy+F.row[2].xyz*vz;
    vec3 dir = normalize(vec3(lv.x,-lv.y,lv.z));
    float z = texelFetch(tWasDepth,ivec2(gl_FragCoord.xy),0).r*2.-1.;
    float ahead = F.proj[2][3]*dot(F.row[2].xyz,vec3(dir.x,-dir.y,dir.z));
    float end = z > .9999995 ? 1e9 : F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2])/max(ahead,.05);
    bool east = abs(dir.x) > abs(dir.z);
    float travel = east ? dir.x : dir.z;
    if (abs(travel) < .10) discard;
    float origin = east ? F.cam.x : F.cam.z;
    float sgn = sign(travel);
    float sec = F.cam.w;
    vec2 wind_xz = F.breeze.xz*(.08+.52*F.breeze.w);
    float slant = east ? wind_xz.y : wind_xz.x;
    vec3 sky_r = mix(vec3(.62,.68,.76),vec3(.026,.038,.062),F.hour.x);
    vec3 sky_s = mix(vec3(.88,.91,.96),vec3(.13,.16,.24),F.hour.x);
    vec3 col = vec3(0.);
    float alpha = 0.;
    if (rain > .01) {
        float w_px = max(1.0,F.port.w*640.);
        for (int j=0;j<7;++j) {
            float plane = (floor(origin/560.)+.5+float(j)*sgn)*560.;
            float t = (plane-origin)/travel;
            if (t < 65. || t > end || t > 5200.) continue;
            vec3 p = F.cam.xyz+dir*t;
            vec2 grid = vec2((east ? p.z : p.x)+p.y*slant+plane*.67, p.y);
            vec2 cell = vec2(84.,540.);
            float col_seed = pr_rnd(vec2(floor(grid.x/cell.x),plane*.013));
            grid.y += cell.y*sec*(6.2+2.4*col_seed);
            vec2 uv = grid/cell;
            float f = pr_rnd(floor(uv)+plane*.007);
            if (f > (.22+.68*rain)) continue;
            vec2 d = fract(uv)-.5-.68*vec2(fract(f*73.11)-.5,fract(f*35.6)-.5);
            float w = max(.85,t*F.port.w*w_px*.72);
            float a = 1.-smoothstep(0.,w,abs(d.x)*cell.x);
            if (a <= .005) continue;
            a *= 1.-smoothstep(16.,82.+60.*col_seed,abs(d.y)*cell.y);
            if (a <= .005 || pr_covered(p)) continue;
            float fade = (1.-smoothstep(2000.,5200.,t))*smoothstep(70.,380.,t);
            vec3 lit_r = sky_r+pr_lamps(p)*2.25;
            lit_r = mix(lit_r,vec3(dot(lit_r,vec3(.33))),.22);
            float k = a*fade*(.048+.11*rain);
            col += lit_r*k;
            alpha = min(1.,alpha+k*.58);
        }
    }
    if (snow > .01) {
        float drift = east ? F.breeze.z : F.breeze.x;
        for (int j=0;j<8;++j) {
            float plane = (floor(origin/380.)+.5+float(j)*sgn)*380.;
            float t = (plane-origin)/travel;
            if (t < 70. || t > end || t > 3800.) continue;
            vec3 p = F.cam.xyz+dir*t;
            vec2 grid = vec2(east ? p.z : p.x, p.y);
            grid.x += plane*.37-sec*drift*(95.+280.*F.breeze.w)+42.*sin(sec*1.1+plane*.01+p.y*.0045);
            grid.y += sec*(175.+65.*pr_rnd(vec2(plane,3.)));
            vec2 uv = grid/155.;
            float f = pr_rnd(floor(uv)+plane*.017);
            if (f > (.14+.56*snow)) continue;
            vec2 d = fract(uv)-.5-.58*vec2(fract(f*73.11)-.5,fract(f*35.6)-.5);
            float r = length(d)*155.;
            float sz = max(5.5+7.5*fract(f*11.3),t*F.port.w*1.6);
            float a = 1.-smoothstep(sz*.25,sz,r);
            if (a <= .005 || pr_covered(p)) continue;
            float fade = (1.-smoothstep(2100.,3800.,t))*smoothstep(75.,280.,t);
            vec3 lit_s = sky_s+pr_lamps(p)*1.15;
            float k = a*fade*mix(.38+.28*snow,.55+.30*snow,F.hour.x);
            col += lit_s*k;
            alpha = min(1.,alpha+k*.85);
        }
    }
    if (alpha <= .002) discard;
    oColour = vec4(col/(1.+dot(col,vec3(.22))),min(alpha,.85));
}
)GLSL";

// ---- the points
const char* const bounce_cs = CITY_HEAVENS R"GLSL(
layout(local_size_x=8, local_size_y=4, local_size_z=8) in;
layout(binding=51) uniform sampler2DArrayShadow tShadow;
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };
layout(std430, binding=19) readonly buffer Lit { uint lit[]; };
layout(rgba16f, binding=0) uniform image3D oBounce[3];
layout(location=0) uniform ivec4 uNow;        // the lowest point of the box, in points of the town; which turn it is
layout(location=1) uniform ivec4 uWas;        // where the box was; 1: it was nowhere
layout(location=2) uniform vec4 uTurn[3];     // the rays of this turn, turned; of the first the w: a point's distance; of the second: how much counts what is new
layout(location=5) uniform ivec4 uHow;        // rays, rays of a point that is new, every how many-eth point
)GLSL" CITY_FIELD R"GLSL(
void main() {
    const ivec3 N = ivec3(BOX);
    ivec3 g = ivec3(gl_GlobalInvocationID), at = uNow.xyz+((g-uNow.xyz)%N+N)%N;
    bool fresh = uWas.w != 0 || any(lessThan(at,uWas.xyz)) || any(greaterThanEqual(at,uWas.xyz+N));
    // Under low light the long rays through the street are expensive. Refresh
    // adjacent probes together so a warp can finish them in the same pass.
    ivec3 group = F.disc.w > 0. ? g/ivec3(4,2,1) : g;
    if (!fresh && (group.x+group.z*3+group.y*5+uNow.w)%uHow.z != 0) return;
    float s = uTurn[0].w;
    vec3 p = (vec3(at)+.5)*s;
    float ground = plan_at(p.xz);
    vec4 a = vec4(0.), b = vec4(0.), c = vec4(0.);
    if (p.y > ground+30. && all(greaterThan(p.xz*F.field.x,vec2(0.))) && all(lessThan(p.xz*F.field.x,vec2(1.)))) {
        int rays = fresh ? uHow.y : uHow.x;
        for (int i=0;i<rays;++i) {
            float y = 1.-(2.*float(i)+1.)/float(rays), r = sqrt(max(0.,1.-y*y)), f = 2.39996323*float(i);
            vec3 e = vec3(cos(f)*r,y,sin(f)*r), d = vec3(dot(uTurn[0].xyz,e),dot(uTurn[1].xyz,e),dot(uTurn[2].xyz,e));
            float t = field_ray(p,d,60.,150.,.13,26);
            vec3 n, l;
            bool sky = t <= 0.;
            if (sky) l = skylight(vec3(d.x,abs(d.y),d.z)); else l = field_seen(p,d,t,n);
            l = min(l,vec3(4.));
            a += vec4(l,1.);
            b += vec4(d*dot(l,vec3(.25,.5,.25)),sky && d.y > 0. ? 2. : 0.);
            c.xyz += d*(l.r-l.b);
        }
        a /= float(rays); b /= float(rays); c /= float(rays);
        if (any(isnan(a)) || any(isnan(b)) || any(isnan(c))) a = b = c = vec4(0.);
    }
    if (!fresh) {
        float k = uTurn[1].w;
        a = mix(imageLoad(oBounce[0],g),a,k); b = mix(imageLoad(oBounce[1],g),b,k); c = mix(imageLoad(oBounce[2],g),c,k);
    }
    imageStore(oBounce[0],g,a); imageStore(oBounce[1],g,b); imageStore(oBounce[2],g,c);
}
)GLSL";
} } }
