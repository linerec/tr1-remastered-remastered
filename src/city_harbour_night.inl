// Harbour water, quay tide bands, port weathering, lamps, railings, night windows and wet-ground streaks.
// Included by city_shaders.h so changes to city_shaders.h stay minimal.
R"GLSL(
// ------------------------------------------------------------------------------------------------- 2400 K streetlamps & wet-sett grazing streaks
vec3 harbour_lamp_rgb(vec4 c) {
    if (c.a > 0. && c.r > .80 && c.g > .35 && c.b < .72 && c.r > c.b * 1.35)
        return mix(c.rgb, vec3(1.0, .55, .19), .68);
    return c.rgb;
}
float harbour_lamp_falloff(float l2, vec4 a, vec4 c, vec3 l) {
    float k = max(0., 1. - l2 / (a.w * a.w));
    if (k <= 0.) return 0.;
    if (c.a < 0.) {
        float arch = mix(.20, 1., smoothstep(.35, -.20, l.y));
        return -k * k * c.a * arch * .55 / (1. + l2 / (5200. * 5200.));
    }
    float cone = smoothstep(-.20, .42, l.y);
    float k3 = k * k * k;
    return k3 * cone * c.a * 1.35 / (1. + l2 / (1180. * 1180.));
}
// Anisotropic grazing streak on wet setts/tarmac (drawn out toward the viewer, not a round blob).
float harbour_wet_spec(vec3 n, vec3 flat_n, vec3 v, vec3 l, float rough, float damp, float pool) {
    vec3 h = normalize(l + v);
    if (v_kind == 0u && damp > .06 && flat_n.y > .85) {
        vec3 vf = normalize(vec3(v.x, 0., v.z) + vec3(1e-5, 0., 0.));
        vec3 vr = vec3(-vf.z, 0., vf.x);
        vec3 N = normalize(mix(flat_n, n, mix(.52, .08, pool)));
        float ndh = max(dot(N, h), .001);
        float tdh = dot(vr, h), bdh = dot(vf, h);
        float ax = mix(.055, .016, pool);
        float ay = mix(.36, .095, pool);
        float ea = (tdh * tdh) / (ax * ax) + (bdh * bdh) / (ay * ay);
        float den = ea + ndh * ndh;
        float D = 1. / max(3.14159 * ax * ay * den * den, .0015);
        float graze = .42 + .58 * pow(clamp(1. - dot(v, flat_n), 0., 1.), 2.0);
        return min(D * .085 * graze, 22.);
    }
    float s = exp2(10. * (1. - rough) + 1.);
    return pow(max(dot(n, h), 0.), s) * (s * .04 + .05);
}
// Puddles only in true hollows and kerbside gutters (never half the carriageway).
float harbour_puddle(vec4 road, float hollow, float flood, float ao, float damp, vec3 flat_n, bool carriage, bool path) {
    float flat_k = smoothstep(.972, .992, flat_n.y);
    float gutter = smoothstep(.80, .50, v_ao) * (carriage ? .38 : path ? .22 : .12);
    float fine_h = noise(v_tex.xz * .0041 + 4.1) * .24 + noise(v_tex.xz * .013 - 2.3) * .12;
    float depth_h = hollow * .70 + fine_h + gutter;
    float lip = depth_h - 1.24 + flood * .72 + .18 * (road.g - .5) - .08 * road.r;
    return smoothstep(-.01, .16, lip) * smoothstep(.35, .78, damp) * flat_k * .88;
}
// Stretched vertical reflections of lit windows, shopfronts and festoons on wet setts/ground.
vec3 harbour_wet_env(vec3 p, vec3 rel, vec3 n, vec3 flat_n, vec3 r, float rough, float damp, float pool, vec3 off) {
    // Use gently damped normal so wet cobble crowns catch stretched vertical reflections instead of scattering into dark joints.
    vec3 rv = normalize(mix(reflect(normalize(rel), flat_n), r, mix(.32, .05, pool)));
    vec4 g0 = glimpsed(rel, flat_n, rv, rough);
    // Sample the upper part of the streak at its weighted centre. A pool
    // still resolves the low, sharp reflection right beside the first ray.
    vec3 r1 = normalize(rv + vec3(0., mix(.11036, .022, pool), 0.));
    vec4 g1 = glimpsed(rel, flat_n, r1, rough * mix(1.21,1.15,pool));
    vec3 f0 = g0.a > .98 ? g0.rgb : mirrored(p, flat_n, rv) * mix(1., .72 - .18 * grey(), F.hour.z);
    vec3 s0 = mix(f0, g0.rgb, g0.a);
    vec3 s1 = g1.a > .05 ? mix(f0, g1.rgb, g1.a) : mirrored(p, flat_n, r1) * mix(1., .72 - .18 * grey(), F.hour.z);
    vec3 streak = mix(s0, s1, mix(.56,.22,pool));
    // Lift bright reflected lights (windows/festoons/lamps) along vertical wet sett crowns.
    vec3 hi = max(max(s0, s1) - vec3(.08), vec3(0.));
    streak += hi * mix(.65, .28, pool) * F.hour.z;
    // Grazing sky & ambient wet sheen across every wet sett so the entire road reads soaked without washing out dark stone.
    vec3 wet_sky = heavens(vec3(rv.x, max(rv.y, .10), rv.z)) * mix(.55, .95, F.hour.x);
    streak = max(streak, wet_sky * .34);
    // By day a wet road is no lake: outside its puddles the sky lies broad on it and a house is hardly more than a darker place.
    float broad = (1. - pool) * (1. - F.hour.z) * .64;
    if (broad > .01) {
        vec3 wide = mirrored(p, flat_n, normalize(rv + vec3(0., .30, 0.))) * .42 + mirrored(p, flat_n, normalize(rv + vec3(0., .85, 0.))) * .58;
        streak = mix(streak, wide * .86, broad);
    }
    return mix(off, streak, smoothstep(.04, .24, damp));
}
)GLSL" R"GLSL(
// ------------------------------------------------------------------------------------------------- night windows: warmth, brightness, drawn curtains, TV blue flicker, shut shops
vec3 harbour_window_look(uint seed, bool shop, bool office, bool shut, bool late, float lit_, vec3 tv,
                         vec2 at, vec2 size, vec2 p, vec2 ray, vec3 roomColour) {
    float a = rnd(seed + 17u), b = rnd(seed + 31u), c = rnd(seed + 47u), d = rnd(seed + 83u);
    float day = (1. - F.hour.x) * (shop ? .42 : .48);
    if (!shop && !office) {
        // Soft furnishings: some windows have curtains drawn fully closed at night, some half-drawn, some open.
        vec2 cloth = (p + ray * 57.) / size;
        float fold = .74 + .20 * sin(cloth.x * 115. + a * 12.) + .06 * sin(cloth.x * 245.);
        bool drawn = F.hour.z > .15 && d < .34;
        float edge = drawn ? (.012 + .022 * c) : (.175 + .065 * b + .018 * sin(5. * cloth.y) - .09 * F.hour.z * step(.62, a));
        float curtain = smoothstep(edge - .012, edge + .004, abs(cloth.x - .03 * (a - .5)));
        vec3 fabric = vec3[5](
            vec3(.56, .46, .34), vec3(.44, .22, .18), vec3(.24, .31, .38), vec3(.34, .38, .26), vec3(.62, .56, .44)
        )[int(c * 4.99)];
        if (drawn) {
            float glow_thru = .68 + .32 * fold;
            roomColour = mix(roomColour, fabric * glow_thru, .88 * curtain);
        } else {
            roomColour = mix(roomColour, (fabric * .52 + vec3(.14, .10, .06)) * fold, .84 * curtain);
            float lace = step(.48, b) * (1. - smoothstep(.018, .028, cloth.y + .009 * cos(170. * cloth.x)));
            roomColour = mix(roomColour, vec3(.56, .50, .42) * fold, lace * .32);
        }
        // Varied warmth & brightness per domestic room.
        vec3 bulb = d < .28 ? vec3(1.00, .58, .24)
                  : d < .62 ? vec3(1.00, .74, .40)
                  : d < .86 ? vec3(1.00, .86, .62)
                  : vec3(.78, .90, 1.00);
        float power = (.48 + 1.08 * fract(a * 5.73 + b * 2.17)) * (drawn ? .76 : 1.0);
        // A few evening homes have a distinct flickering blue television glow.
        float tv_pick = rnd(seed + 229u);
        vec3 tv_col = tv;
        float tv_on = 0.;
        if (F.hour.z > .18 && lit_ > .04 && tv_pick < .20) {
            float flk = .76 + .24 * sin(F.cam.w * 4.1 + float(seed & 255u)) * cos(F.cam.w * 7.3 + a * 19.);
            vec3 blue_t = vec3(.18, .54, 1.18) * flk;
            tv_col = max(tv_col * 1.5, blue_t * (.75 + .45 * b));
            tv_on = 1.;
        }
        float lamp = lit_ * power * (tv_on > .5 ? .14 : 1.08);
        vec3 light_ = day * vec3(.86, .95, 1.04) + lamp * bulb + tv_col * (1.25 - .38 * (drawn ? 1. : 0.));
        vec3 out_c = roomColour * light_;
        if (tv_on > .5) out_c += tv_col * (.24 - .10 * (drawn ? 1. : 0.));
        return out_c;
    }
    if (shop && shut && (!late || F.cells.z > 0.)) {
        // Shops dark after hours, except for one small warm back/security lamp inside.
        vec2 uv_w = clamp(at, 0., 1.);
        vec2 lp = vec2(.24 + .52 * a, .56 + .24 * b);
        float d2 = dot((uv_w - lp) * vec2(1.4, 1.0), (uv_w - lp) * vec2(1.4, 1.0));
        float one_lamp = exp(-d2 * 10.5) * (.22 + .26 * c) * F.hour.z;
        vec3 light_ = day * vec3(.86, .95, 1.04) + vec3(.018, .017, .016) * F.hour.z + vec3(1.0, .68, .32) * one_lamp;
        if (b > .35) {
            vec2 bars = (p + ray * 50.) / vec2(72., 108.);
            vec2 dist = abs(fract(bars) - .5);
            vec2 wire = 1. - smoothstep(vec2(.02), vec2(.055) + .4 * fwidth(bars), dist);
            roomColour = mix(roomColour, vec3(.09, .095, .092), max(wire.x, wire.y) * .86);
        }
        return roomColour * light_;
    }
    float lamp = shop ? (.42 + .64 * display_light()) * (.78 + .44 * a) : lit_ * (.75 + .65 * b);
    vec3 warm_s = mix(vec3(1.0, .74, .42), vec3(.96, .96, .92), b * .75);
    return roomColour * (day * vec3(.86, .95, 1.04) + lamp * warm_s + tv);
}
)GLSL" R"GLSL(
// ------------------------------------------------------------------------------------------------- river and harbour tidal estuary water
// 5 rotated wave octaves of distinct wavelengths so there is zero visible tiling from any bridge.
float harbour_chop_h(vec2 u, float t, vec2 wind_dir, float fine_k) {
    // u in metres
    vec2 w1 = u * .28 + wind_dir * t * .22;
    vec2 w2 = (mat2(.80, .60, -.60, .80) * u) * .88 - wind_dir.yx * t * .42;
    vec2 w3 = (mat2(.52, -.85, .85, .52) * u) * 2.35 + (wind_dir * .7 + vec2(.3, -.4)) * t * .85;
    vec2 w4 = (mat2(-.73, .68, -.68, -.73) * u) * 5.80 + vec2(-t * 1.1, t * .92);
    float h = .42 * noise(w1) + .27 * noise(w2) + .18 * noise(w3) + .09 * noise(w4);
    if (fine_k > .02) {
        vec2 w5 = (mat2(.39, .92, -.92, .39) * u) * 13.5 + vec2(t * 1.6, -t * 1.3);
        h += .045 * fine_k * noise(w5);
    }
    return h;
}
void harbour_water(vec3 rel, vec3 p, vec4 c, vec3 feet, float lace, float bead, vec2 rings, bool bank, inout Surf s) {
    vec2 u = p.xz / 434.;
    float dist = length(rel);
    float sec = F.cam.w;
    float wind = max(.28, F.breeze.w);
    vec2 wdir = length(F.breeze.xz) > .05 ? normalize(F.breeze.xz) : vec2(.82, .57);
    float near = 1. - smoothstep(6000., 26000., dist);
    float fine_k = 1. - smoothstep(4500., 16000., dist);
    float fade = (1. / (1. + dist / 24000.)) * (.48 + .72 * wind);

    // Detect nearby quay walls & bridge piers via plan_at() in addition to shoreAt().
    float wall_occ = 0., corner_k = 0.;
    if (F.field.w > 0. && !abroad(p)) {
        float r1 = 620., r2 = 1650.;
        float hN = step(p.y + 380., plan_at(p.xz + vec2(0., r1)));
        float hS = step(p.y + 380., plan_at(p.xz - vec2(0., r1)));
        float hE = step(p.y + 380., plan_at(p.xz + vec2(r1, 0.)));
        float hW = step(p.y + 380., plan_at(p.xz - vec2(r1, 0.)));
        float near_w = min(1., hN + hS + hE + hW);
        float wN = step(p.y + 380., plan_at(p.xz + vec2(0., r2)));
        float wS = step(p.y + 380., plan_at(p.xz - vec2(0., r2)));
        float wE = step(p.y + 380., plan_at(p.xz + vec2(r2, 0.)));
        float wW = step(p.y + 380., plan_at(p.xz - vec2(r2, 0.)));
        wall_occ = clamp(near_w * .70 + (wN + wS + wE + wW) * .22, 0., 1.);
        corner_k = clamp((hN + hS) * (hE + hW) + (wN + wS) * (wE + wW) * .45, 0., 1.);
    }
    float edge_d = bank ? min(abs(c.x), c.w) : 9.;
    float wall_prox = max(wall_occ, 1. - smoothstep(.2, 3.2, edge_d));

    // Multi-scale wind chop gradient (finite difference in metres, zero tiling).
    float eps = mix(.09, .24, smoothstep(3000., 22000., dist));
    float h0 = harbour_chop_h(u, sec, wdir, fine_k);
    float hx = harbour_chop_h(u + vec2(eps, 0.), sec, wdir, fine_k);
    float hz = harbour_chop_h(u + vec2(0., eps), sec, wdir, fine_k);
    vec2 slope = vec2(h0 - hx, h0 - hz) / eps * (.26 * fade * (1. - .30 * wall_prox));
    if (bank) {
        slope += feet.xy;
        slope += vec2(sin(edge_d * 11. - sec * 4.2), cos(edge_d * 9.5 - sec * 3.8)) * .055 * exp(-1.1 * edge_d);
    }
    if (near > .01) slope += rings * near;
    s.n = normalize(vec3(slope.x, 1., slope.y));

    vec3 v = normalize(rel), r = reflect(v, s.n);
    if (v.y > 0.) {
        vec3 o = refract(v, -s.n, 1.33);
        float w = smoothstep(.62, .80, dot(v, s.n));
        s.emit = mix(F.mist.rgb * 1.7, dot(o, o) > 0. ? heavens(normalize(o)) * .75 : F.mist.rgb * 1.7, w);
        s.n = -s.n; s.c = vec3(0.); s.rough = .1; s.mirror = 0.;
        return;
    }
    r.y = abs(r.y);
    float ndv = clamp(dot(-v, s.n), 0., 1.);
    float fres = .025 + .975 * pow(1. - ndv, 5.);

    // Sky AND quay/bridge/building reflection broken by the chop.
    float shut = openness(p + vec3(r.x, 0., r.z) * 8000.);
    vec3 refl = heavens(r) * mix(.34, 1., shut);
    if (F.field.w > 0. && !abroad(p) && dist < 85000.) {
        vec4 gl = glimpsed(rel, s.n, r, .045);
        vec3 mir = gl.a > .98 ? gl.rgb : mirrored(p, s.n, r) * mix(1., .72 - .22 * grey(), F.hour.z);
        refl = mix(mir, gl.rgb, gl.a);
    }
    // Darker close to quay walls and bridge piers.
    float dark_w = mix(1.0, .42, wall_prox);
    vec3 body = mix(vec3(.011, .021, .019), vec3(.003, .006, .010), F.hour.x) * dark_w;
    refl *= mix(1.0, .62, wall_prox);
    s.emit = mix(body, refl, clamp(fres * .92, 0., .94));

    // Sun & moon chop sparkle.
    float sun = pow(max(dot(r, F.sun.xyz), 0.), 360.) * F.sun.w * (1. - grey());
    if (F.disc.w > 0. && sun > .001) sun *= mix(1.,sunlight_(rel,vec3(0.,1.,0.)),F.disc.w);
    s.emit += mix(vec3(1., .86, .62),F.disc.rgb,F.disc.w) * sun * 4.2 * dark_w;
    if (F.hour.x > .05) {
        vec3 moon_d = normalize(vec3(-.45, .58, -.68));
        float mglint = pow(max(dot(r, moon_d), 0.), 110.) * F.hour.x * (1. - .85 * grey()) * (1. - F.bank.z);
        s.emit += vec3(.42, .54, .72) * mglint * .85;
    }
    if (burning > .05) {
        vec3 wshine;
        h_damp = 1.; h_pool = .28; h_flat_n = vec3(0., 1., 0.);
        lamps_at(p, s.n, -v, .14, wshine);
        h_damp = 0.; h_pool = 0.;
        s.emit += wshine * 1.15;
    }

    // Foam & floating drift at quay corners and pier seams.
    float f_n = noise(u * 3.8 + vec2(sec * .04, -sec * .03)) * .62 + noise(u * 11.5 - sec * .06) * .38;
    float wall_foam = smoothstep(.52, .82, f_n + corner_k * .24) * smoothstep(.38, .92, wall_prox) * (1. - smoothstep(10000., 34000., dist));
    float drift = smoothstep(.76, .88, noise(u * 19. + vec2(sec * .02, 0.))) * smoothstep(.45, .95, wall_prox + corner_k * .5) * near;
    float foam = min(1., lace + wall_foam * .62 + feet.z + bead);
    vec3 foam_c = mix(vec3(.48, .50, .45), vec3(.08, .09, .10), F.hour.x * .85);
    vec3 drift_c = vec3(.09, .08, .04) * (1. - .82 * F.hour.x);
    s.c = mix(body * .8, foam_c, foam);
    s.c = mix(s.c, drift_c, drift * .75);
    s.emit *= 1. - .72 * max(foam, drift * .7);
    s.rough = mix(.07, .55, foam);
    s.mirror = fres;
}
)GLSL" R"GLSL(
// ------------------------------------------------------------------------------------------------- quay walls, bridge piers, port apron, cranes, ships, containers, lamps, railings
// Tiny 4x5 uppercase stencil glyphs for invented container marks (zero texture cost).
const uint HGLYPH[16] = uint[16](
    0x69F99u, // 0: A
    0xE9E9Eu, // 1: B
    0x69896u, // 2: C
    0xE999Eu, // 3: D
    0xF8E8Fu, // 4: E
    0x99F99u, // 5: H
    0x9AC99u, // 6: K
    0x8888Fu, // 7: L
    0x9FF99u, // 8: M
    0x9DFB9u, // 9: N
    0x69996u, // 10: O
    0xE9E88u, // 11: P
    0xE9EA9u, // 12: R
    0x7861Eu, // 13: S
    0xF4444u, // 14: T
    0x99996u  // 15: U
);
float h_glyph(uint g, vec2 q) {
    if (q.x < 0. || q.x >= 4. || q.y < 0. || q.y >= 5.) return 0.;
    int ix = 3 - int(q.x), iy = 4 - int(q.y);
    return float((HGLYPH[g & 15u] >> uint(iy * 4 + ix)) & 1u);
}
// Quay walls & bridge piers: 40-60 cm green-brown algae tide band, wet dark stone above, pale lime runs from joints.
void quay_tide_band(vec3 wp, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind != 0u || abs(flat_n.y) > .58 || wp.z < 0.) return;
    if (m != 11u && m != 12u && m != 13u && m != 15u && m != 17u && m != 54u) return;
    float h = (wp.y + 2560.) / 434. - F.coast[0].y*(1.-smoothstep(112.,158.,wp.z/1024.));
    if (h < -.65 || h > 6.2) return;
    // Exclude dry inland retaining walls well above water that have no shore proximity.
    if (h > 2.2 && F.coast[0].z > .5) {
        vec4 sh = shoreAt(wp.xz / 434.);
        if (sh.x < -4.5) return;
    }
    float along = (abs(flat_n.x) > abs(flat_n.z) ? wp.z : wp.x) / 434.;
    float n1 = noise(vec2(along * .85, h * .45));
    float n2 = noise(vec2(along * 3.7, h * 2.9));
    float n3 = noise(vec2(along * 11.5, h * 7.2));
    // 1. 40 to 60 cm green-brown algae tide band right above waterline.
    float top_algae = .46 + .18 * n1 + .07 * (n2 - .5);
    float algae = (1. - smoothstep(top_algae - .14, top_algae + .09, h)) * smoothstep(-.45, .02, h);
    float algae_tex = .58 + .42 * smoothstep(.22, .78, n2 * .65 + n3 * .35);
    vec3 algae_col = mix(vec3(.034, .064, .016), vec3(.058, .054, .018), n2);
    s.c = mix(s.c, algae_col * algae_tex, algae * .90);
    s.rough = mix(s.rough, .24 + .16 * n3, algae * .85);
    // 2. Wet dark capillary stone band above algae (0.5 .. 1.45 m).
    float wet_top = 1.20 + .35 * n1;
    float wet_stone = (1. - smoothstep(top_algae, wet_top, h)) * smoothstep(top_algae - .18, top_algae + .08, h);
    s.c *= 1. - .50 * wet_stone * (.72 + .28 * n2);
    s.rough = mix(s.rough, .28, wet_stone * .72);
    // 3. Pale lime-mortar efflorescence runs weeping down from horizontal joints.
    float run_col = smoothstep(.54, .82, noise(vec2(along * 2.4 + 3.1, floor(h * 1.1) * .37)));
    float streak = smoothstep(.38, .74, noise(vec2(along * 14.0, h * .55)));
    float joint = smoothstep(.16, .92, fract(-h * 2.85 + .15 * n2));
    float lime = run_col * streak * (.38 + .62 * joint) * smoothstep(.55, 1.30, h) * (1. - smoothstep(4.8, 6.0, h));
    s.c = mix(s.c, vec3(.62, .60, .54) * (.82 + .22 * n3), lime * .62);
    s.rough = mix(s.rough, .92, lime * .45);
}
// Port concrete apron (4 x 4 m slabs with tar seams, tyre marks, oil & shallow puddles).
void port_apron(vec3 wp, vec3 rel, vec3 flat_n, inout Surf s) {
    if (v_kind != 0u || flat_n.y < .85) return;
    if (wp.x < 350. * S || wp.z < 245. * S || wp.z > 425. * S) return;
    // Align slab grid with the berth quay angle (9 degrees) for authentic poured port apron.
    float ca = .9877, sa = .1564;
    vec2 q = vec2(wp.x * ca + wp.z * sa, -wp.x * sa + wp.z * ca) / (4.0 * 434.);
    vec2 sid = floor(q), f = fract(q);
    uint sh = hash(uint(int(sid.x) + 4096) * 7919u ^ uint(int(sid.y) + 4096) * 104729u);
    float slab_tone = .86 + .20 * rnd(sh) - .06 * noise(wp.xz * .0014);
    float grit = noise(wp.xz * .038) * .6 + noise(wp.xz * .14) * .4;
    // Neutral weathered port concrete (remove pink cast of raw granite/concrete texture).
    float lum = dot(s.c, vec3(.30, .55, .15));
    s.c = mix(s.c, vec3(lum * .95, lum * .94, lum * .89), .85) * slab_tone * (.88 + .20 * grit);
    // 4 x 4 m dark tar expansion seams (~3.5 cm wide, crisp and visible at distance).
    float edge = min(min(f.x, 1. - f.x), min(f.y, 1. - f.y));
    float w_seam = max(.009 + .003 * noise(wp.xz * .045), length(fwidth(q)) * .75);
    float tar = 1. - smoothstep(w_seam * .45, w_seam * 1.45, edge);
    float bleed = (1. - smoothstep(w_seam, w_seam * 4.5, edge)) * (.35 + .45 * noise(wp.xz * .025));
    s.c = mix(s.c * (1. - .26 * bleed), vec3(.032, .033, .036), tar * .92);
    s.rough = mix(mix(.86, .74, grit), .24, tar);
    // Subtle hairline slab cracks on ~24% of slabs.
    if (rnd(sh + 3u) < .24) {
        float cr = abs(f.x - .5 + .22 * sin(f.y * 6. + rnd(sh + 5u) * 6.)) + .04 * (noise(wp.xz * .06) - .5);
        float cl = (1. - smoothstep(.002, .008, cr)) * smoothstep(.05, .25, f.y) * smoothstep(.95, .75, f.y);
        s.c *= 1. - .50 * cl;
    }
    // HGV / straddle-carrier tyre marks and oil drips.
    float lane = sin(q.y * 3.14159 + noise(wp.xz * .0006) * 2.2);
    float tyre = smoothstep(.74, .97, abs(lane)) * smoothstep(.32, .76, noise(wp.xz * .0022 + 9.));
    s.c *= 1. - .28 * tyre;
    s.rough = mix(s.rough, .62, tyre * .5);
    float oil = smoothstep(.74, .91, noise(wp.xz * .0055 + 17.) * .7 + noise(wp.xz * .021) * .3);
    s.c *= 1. - .36 * oil;
    s.rough = mix(s.rough, .32, oil * .6);
    // Shallow residual port puddles in slab dips even on dry/damp days.
    float dip = noise(wp.xz * .0016 + 31.) * .65 + noise(wp.xz * .0065) * .35;
    float pud = smoothstep(.73, .83, dip) * (1. - tar) * smoothstep(32000., 5000., length(rel));
    if (pud > .02) {
        s.c *= 1. - .40 * pud;
        s.rough = mix(s.rough, .04, pud);
        s.n = normalize(mix(s.n, flat_n, pud * .92));
        vec3 rr = reflect(normalize(rel), flat_n);
        s.emit += heavens(vec3(rr.x, abs(rr.y), rr.z)) * .22 * pud * (1. - .72 * F.hour.x);
    }
}
)GLSL" R"GLSL(
// Gantry cranes & ship hulls (mat 60 plating): salt-chalked paint, rust from rivets/scuppers, draft marks, grease.
void port_steel_weather(vec3 wp, vec3 flat_n, inout Surf s) {
    if (v_kind != 1u) return;
    float h_m = (wp.y + 2560.) / 434.;
    bool ship_hull = wp.y < 7800. && wp.x > 365. * S && wp.z > 290. * S && wp.z < 345. * S;
    float n1 = noise(v_tex.xy * .0016 + v_tex.zz * .0016);
    float n2 = noise(v_tex.xy * .0075 + v_tex.zz * .0075 + 7.3);
    float n3 = noise(v_tex.xy * .032 + v_tex.zz * .032);
    // Salt-chalked paint: dusty sun/sea-air chalking, strongest on upper & spray faces.
    float lum = dot(s.c, vec3(.299, .587, .114));
    float chalk = (.18 + .26 * n1) * (ship_hull ? (1. + .55 * (1. - smoothstep(.5, 3.2, h_m))) : 1.0);
    s.c = mix(s.c, vec3(lum * .82 + .065, lum * .84 + .070, lum * .87 + .075), clamp(chalk, 0., .55));
    s.rough = clamp(mix(s.rough, .78, .52 + .28 * n1), .44, .94);
    // Welded/riveted plate grid & vertical rust tears weeping from rivets and scuppers.
    float along = abs(flat_n.z) > abs(flat_n.x) ? v_tex.x : v_tex.z;
    float px = fract(along / (ship_hull ? 2400. : 1100.));
    float py = fract(v_tex.y / (ship_hull ? 950. : 760.));
    float seam = (1. - smoothstep(.0, .022, min(px, 1. - px))) + (1. - smoothstep(.0, .028, min(py, 1. - py)));
    s.c *= 1. - .22 * min(seam, 1.);
    // Scupper / rivet rust tears running vertically down.
    float col_h = noise(vec2(floor(along / (ship_hull ? 2800. : 900.)) * 3.7, floor(v_tex.y / 1200.) * 1.9));
    float drip_x = 1. - smoothstep(.04, .18 + .12 * n2, abs(fract(along / (ship_hull ? 2800. : 900.)) - .5));
    float drip_y = smoothstep(.0, .85, fract(-v_tex.y / (ship_hull ? 2400. : 1400.) + col_h * .4));
    float rust = drip_x * drip_y * smoothstep(.32, .72, col_h + .32 * n2) * (1. - abs(flat_n.y));
    // Extra waterline salt, hull rust & painted white draft marks on ship hull.
    if (ship_hull) {
        if (h_m < 2.2) {
            float salt = (1. - smoothstep(.2, 2.0, h_m)) * smoothstep(.35, .75, n2);
            s.c = mix(s.c, vec3(.48, .50, .49), salt * .42);
            rust = max(rust, (1. - smoothstep(.1, 1.4, h_m)) * smoothstep(.42, .78, n2) * .65);
        }
        // Crisp metric draft marks at bow, midship & stern verticals (y = 0.5..4.2 m above waterline).
        float d_bow = min(abs(v_tex.x - 33200.), min(abs(v_tex.x - 1800.), abs(v_tex.x + 33200.)));
        if (d_bow < 160. && h_m > .4 && h_m < 4.5 && abs(flat_n.y) < .35) {
            float bar_y = fract(h_m * 1.8);
            float mark = step(.42, bar_y) * step(bar_y, .72) * (1. - smoothstep(65., 115., d_bow));
            s.c = mix(s.c, vec3(.72, .72, .68), mark * .85);
        }
    }
    vec3 rust_c = vec3(.21, .074, .026) * (.72 + .46 * n3);
    s.c = mix(s.c, rust_c, clamp(rust * .85, 0., .85));
    s.rough = mix(s.rough, .90, clamp(rust, 0., 1.));
    // Hydraulic grease near gantry bogies/sill & trolley rails.
    if (!ship_hull) {
        float bogie = (1. - smoothstep(200., 1450., v_tex.y)) + (1. - smoothstep(0., 700., abs(v_tex.y - 13450.))) * .7;
        float grease = clamp(bogie, 0., 1.) * smoothstep(.46, .82, n2 * .7 + n3 * .3);
        s.c = mix(s.c, vec3(.024, .022, .020), grease * .72);
        s.rough = mix(s.rough, .26, grease * .65);
    }
}
// Shipping containers (mat 20 corrugated): dents, faded salt colours, rust, invented marks.
void port_container_weather(vec3 flat_n, inout Surf s) {
    if (v_kind != 1u) return;
    // Skip crane machine houses high up on gantry booms (y > 12500u).
    bool is_house = v_tex.y > 12500.;
    // Per-container deterministic hash from 6 m x 2.6 m x 2.5 m box cell in local prop space.
    vec3 box_id = floor((v_tex + vec3(20000., 100., 20000.)) / vec3(2650., 1124., 1080.));
    uint cid = hash(uint(int(box_id.x)) * 7919u ^ uint(int(box_id.y)) * 104729u ^ uint(int(box_id.z)) * 1299709u ^ v_seed);
    float r0 = rnd(cid), r1 = rnd(cid + 3u), r2 = rnd(cid + 7u);
    // Fade & salt-chalk overly saturated Lego container paint.
    float lum = dot(s.c, vec3(.299, .587, .114));
    float fade = .32 + .28 * r0;
    s.c = mix(s.c, vec3(lum * .88 + .055, lum * .87 + .055, lum * .84 + .050), fade);
    s.c *= .82 + .30 * r1;
    // Vertical trapezoidal ribs (16 cm pitch) + dents bending normals.
    float side = abs(flat_n.z) > abs(flat_n.x) ? v_tex.x : v_tex.z;
    float rib = sin(side * (6.28318 / 72.));
    float dent = noise(vec2(side * .0024 + r0 * 11., v_tex.y * .0030 + r1 * 7.)) - .5;
    float dent_hi = smoothstep(.20, .44, abs(dent));
    s.c *= (.90 + .12 * rib) * (1. - .16 * dent_hi);
    s.n = normalize(s.n + vec3(rib * .16 + dent * .36, dent * .24, rib * .12));
    s.rough = clamp(.68 + .22 * r2, .52, .94);
    // Rust streaks at lower rail & scraped ribs.
    float y_in = fract((v_tex.y + 40.) / 1124.);
    float n_r = noise(vec2(side * .0055 + r1 * 9., v_tex.y * .0075));
    float rust = smoothstep(.52, .82, n_r + (1. - smoothstep(0., .26, y_in)) * .35 + dent_hi * .34);
    s.c = mix(s.c, vec3(.21, .076, .028) * (.75 + .4 * n_r), rust * .78);
    // Bold invented stencil marks & reporting codes on container side walls (KMSU / MRDN / NSEA / ALDR).
    if (!is_house && abs(flat_n.y) < .35) {
        vec2 loc = vec2(fract((side + 1200.) / 2630.), y_in);
        if (loc.y > .34 && loc.y < .84 && loc.x > .06 && loc.x < .92) {
            uint line_id = cid % 4u;
            uint codes[4] = uint[4](
                (6u) | (8u << 4) | (13u << 8) | (15u << 12),
                (8u) | (12u << 4) | (3u << 8) | (9u << 12),
                (9u) | (13u << 4) | (4u << 8) | (0u << 12),
                (0u) | (7u << 4) | (3u << 8) | (12u << 12)
            );
            float ch_x = (loc.x - .10) / .135;
            int ci = int(floor(ch_x));
            float ink = 0.;
            if (ci >= 0 && ci < 4 && loc.y > .44 && loc.y < .78) {
                uint g = (codes[line_id] >> uint(ci * 4)) & 15u;
                vec2 gq = vec2(fract(ch_x) * 4.8, (loc.y - .44) / .34 * 5.0);
                ink = h_glyph(g, gq);
            }
            // High-contrast stripe & reporting box beside the 4-letter shipping mark.
            if (loc.x > .67 && loc.x < .90 && abs(loc.y - .66) < .055) ink = max(ink, .90);
            if (loc.x > .67 && loc.x < .84 && abs(loc.y - .54) < .030) ink = max(ink, .72);
            float wear = .64 + .36 * noise(vec2(side * .02, v_tex.y * .02));
            vec3 mark_c = (line_id == 1u || line_id == 3u) ? vec3(.78, .76, .70) : vec3(.80, .74, .54);
            s.c = mix(s.c, mark_c, ink * .86 * wear * (1. - rust * .72));
        }
    }
}
)GLSL" R"GLSL(
// Cast-iron lamp posts, galvanised tall road lamps, white quay railings, worn bollards, dirty lantern glass.
void harbour_furniture_weather(vec3 wp, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind != 1u) return;
    // 1. Cast-iron Victorian lamp posts (lamp_old: tint 0xff20221c, mat 21): chipped paint at chest height, rust at foot.
    if (m == 21u && v_tint == 0xff20221cu && v_tex.y < 2380. && max(abs(v_tex.x), abs(v_tex.z)) < 360.) {
        float h_m = v_tex.y / 434.;
        float ang = atan(v_tex.z, v_tex.x);
        float seed_f = float(v_seed & 1023u) * .37;
        float n1 = noise(vec2(ang * 3.1 + seed_f, h_m * 4.5));
        float n2 = noise(vec2(ang * 9.5 - seed_f * 2., h_m * 16.0));
        s.c = vec3(.026, .028, .031) * (.85 + .30 * n1);
        s.rough = .38 + .16 * n2;
        s.metal = .35;
        // Chipped paint at chest height (0.85..1.65 m) exposing pale grey primer & bare iron.
        float chest = smoothstep(.75, 1.05, h_m) * (1. - smoothstep(1.45, 1.78, h_m));
        float chip = chest * smoothstep(.56, .74, n1 * .62 + n2 * .38);
        vec3 primer = mix(vec3(.24, .25, .24), vec3(.14, .09, .05), smoothstep(.66, .84, n2));
        s.c = mix(s.c, primer, chip * .86);
        s.rough = mix(s.rough, .72, chip);
        // Rust creeping up from the foot (0..0.34 m), dark weathered iron oxide (never bright orange).
        float foot = 1. - smoothstep(.04, .32 + .10 * n1, h_m);
        float rust = foot * smoothstep(.42, .78, n1 * .45 + n2 * .55);
        s.c = mix(s.c, vec3(.115, .044, .018) * (.65 + .55 * n2), rust * .82);
        s.rough = mix(s.rough, .90, rust);
        return;
    }
    // 2. Tall galvanised road lamps (lamp_tall / lamp_double: tint 0xff7e7e78, mat 21): zinc spangle, base door, foot rust.
    if (m == 21u && v_tint == 0xff7e7e78u && v_tex.y < 4350. && abs(v_tex.x) < 140.) {
        float h_m = v_tex.y / 434.;
        float ang = atan(v_tex.z, v_tex.x);
        float spangle = noise(vec2(ang * 14. + float(v_seed & 255u), h_m * 28.)) * .6 + noise(vec2(ang * 4.5, h_m * 6.)) * .4;
        // Oxidised galvanised zinc shaft, darker weathered aluminium lantern hood at top.
        bool hood = v_tex.z > 520. && v_tex.y > 3780.;
        s.c = hood ? vec3(.28, .29, .30) * (.85 + .22 * spangle) : vec3(.36, .38, .39) * (.84 + .28 * spangle);
        s.metal = hood ? .42 : .58;
        s.rough = hood ? .56 : (.42 + .18 * spangle);
        // Inspection door seam & keyhole detail on lower compartment (y = 0.28..0.94 m).
        if (h_m > .26 && h_m < .96 && abs(v_tex.z) > 25.) {
            float dx = abs(v_tex.x) / 36.;
            float dy = abs(h_m - .61) / .31;
            float seam = (1. - smoothstep(.84, .98, max(dx, dy))) * smoothstep(.74, .86, max(dx, dy));
            float lock = 1. - smoothstep(.04, .10, length(vec2(v_tex.x / 38., (h_m - .81) * 3.5)));
            s.c *= 1. - .72 * max(seam, lock);
            if (max(dx, dy) < .84) s.c *= .90;
        }
        // Coastal rust & damp splash at the foot (0..0.26 m).
        float foot = (1. - smoothstep(.04, .26, h_m)) * smoothstep(.42, .76, spangle);
        s.c = mix(s.c, vec3(.14, .058, .026), foot * .72);
        s.rough = mix(s.rough, .88, foot);
        return;
    }
    // 3. White quay railings (railing: tint 0xffffffff, mat 21): flaked paint, irregular rust at joints & sockets.
    if (m == 21u && v_tint == 0xffffffffu && abs(v_tex.x) <= 525. && v_tex.y <= 495. && abs(v_tex.z) <= 85.) {
        float wx = wp.x / 434., wz = wp.z / 434., h_m = v_tex.y / 434.;
        float patch_k = smoothstep(.24, .82, noise(vec2(wx * .34 + 1.7, wz * .34 - 2.9)));
        float n1 = noise(vec2(wx * 2.1 + wz * 1.7, h_m * 5.5));
        float n2 = noise(vec2(wx * 9.3 - wz * 7.1, h_m * 22.0));
        // Weathered coastal off-white paint (never flat bright white).
        s.c = vec3(.61, .59, .54) * (.88 + .18 * n1);
        s.rough = .46 + .20 * n2;
        s.metal = .08;
        // Irregular rust concentrated at select post sockets, ball collars and bar-to-post joints.
        float at_post = min(min(abs(v_tex.x + 457.), abs(v_tex.x)), abs(v_tex.x - 457.));
        float at_bar = min(min(abs(v_tex.y - 140.), abs(v_tex.y - 270.)), abs(v_tex.y - 400.));
        float joint = (1. - smoothstep(10., 40., at_post)) * (1. - smoothstep(10., 38., at_bar));
        float foot = 1. - smoothstep(8., 56., v_tex.y);
        float collar = smoothstep(405., 438., v_tex.y) * (1. - smoothstep(442., 470., v_tex.y));
        float rust_m = clamp(joint * 1.05 + foot * .85 + collar * .45, 0., 1.) * smoothstep(.34, .74, n1 * .5 + n2 * .5) * (.22 + .78 * patch_k);
        // Flaked paint patches along rails exposing dull grey primer & weathered dark iron rust.
        float flake = smoothstep(.66, .80, n1 * .55 + n2 * .45);
        s.c = mix(s.c, vec3(.34, .35, .34), flake * .60);
        s.c = mix(s.c, vec3(.16, .058, .022) * (.70 + .50 * n2), clamp(rust_m + flake * .30 * smoothstep(.52, .82, n2), 0., .85));
        s.rough = mix(s.rough, .90, clamp(rust_m + flake * .5, 0., 1.));
        return;
    }
    // 4. Quay bollards (bollard_quay: mat 22, y <= 300): rusted iron foot, worn bright steel waist & horns.
    if (m == 22u && v_tex.y <= 305. && max(abs(v_tex.x), abs(v_tex.z)) < 145.) {
        float h_m = v_tex.y / 434.;
        float ang = atan(v_tex.z, v_tex.x);
        float rub = smoothstep(.22, .42, h_m) * (1. - smoothstep(.56, .68, h_m));
        float cap = smoothstep(.56, .65, h_m);
        float n = noise(vec2(ang * 5. + float(v_seed & 127u), h_m * 14.));
        float bright = clamp(rub * (.72 + .28 * n) + cap * .55 * n, 0., 1.);
        s.c = mix(vec3(.14, .062, .028) * (.75 + .4 * n), vec3(.44, .46, .48) * (.85 + .25 * n), bright);
        s.metal = mix(.22, .86, bright);
        s.rough = mix(.86, .24, bright);
    }
}
// Lantern glass with dirt & warm 2400 K filament core (replaces flat solid-white lantern glass).
void harbour_lantern_glass(vec3 rel, vec3 flat_n, float on, vec3 cell_, inout Surf s) {
    float ang = atan(v_tex.z, v_tex.x);
    float pane_y = fract((v_tex.y - 1830.) / 260.);
    float dirt = noise(vec2(ang * 5.5 + float(v_seed & 255u), v_tex.y * .042)) * .6 + noise(vec2(ang * 14., v_tex.y * .12)) * .4;
    float edge_soot = smoothstep(.18, .0, min(pane_y, 1. - pane_y)) + smoothstep(.62, .88, dirt) * .45;
    vec3 v = normalize(-rel);
    float face = abs(dot(v, flat_n));
    // By day: dusty semi-reflective glass with dark soot edges, not an opaque white block.
    vec3 day_glass = mix(vec3(.24, .26, .25), vec3(.08, .08, .07), clamp(edge_soot * .65, 0., .75));
    vec3 refl = heavens(reflect(-v, flat_n)) * (.18 + .42 * pow(1. - face, 3.));
    s.c = day_glass;
    s.rough = clamp(.16 + .48 * edge_soot, .12, .72);
    // By night: warm 2400 K bright mantle core in the center, warmer amber toward dirty glass edges.
    float core = pow(max(0., face), 2.2) * smoothstep(.0, .35, min(pane_y, 1. - pane_y));
    vec3 glow_core = mix(vec3(1.0, .50, .14), vec3(1.55, 1.08, .48), core);
    float dirty_atten = 1. - .42 * clamp(edge_soot, 0., 1.);
    s.emit = refl * (1. - .85 * F.hour.x) + glow_core*vec3(cell_.rg,cell_.b+max(0.,cell_.r-cell_.g)) * on * .92 * dirty_atten;
}
void harbour_surface(vec3 wp, vec3 rel, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind == 0u) {
        quay_tide_band(wp, flat_n, m, s);
    } else if (v_kind == 1u) {
        if (m != 60u && m != 20u) harbour_furniture_weather(wp, flat_n, m, s);
    }
}
)GLSL"
