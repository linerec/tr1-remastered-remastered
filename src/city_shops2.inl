// Shop fronts, English high-street colours, scuffed wood, Victorian pub tiles,
// frosted pub panes, reflective shop glass, corner stickers, OPEN/CLOSED cards,
// sale banners, raised gilt/plastic signage, and weathered canvas awnings.
// Included by city_shaders.h so changes to city_shaders.h stay minimal.

#define CITY_SHOPS2_COMMON R"GLSL(
bool shops2_is_shop(uint mod_) { return mod_ >= 37u && mod_ <= 42u; }
uint shops2_pick_paint(uint f_seed, uint k, uint orig_paint, uint mod_) {
    // 1980s loud shopfronts on three specific 1980s trades (Victory Video, Golden Fry, Portside Radio)
    uint s_id = hash(f_seed ^ (k * 2654435u)) % 64u;
    if (mod_ != 37u) {
        if (s_id == 36u) return 0xFFA64016u; // 1980s electric royal blue
        if (s_id == 26u) return 0xFF2026B2u; // 1980s bright postbox red
        if (s_id == 44u) return 0xFF1882C2u; // 1980s bold mustard-amber
    }
    if (k == 0u) return orig_paint;
    // Curated English high-street palette (AABBGGRR): neighbours in a multi-bay facade never alike
    const uint kPal[10] = uint[10](
        0xFF20381Au, // bottle green
        0xFF221A54u, // oxblood
        0xFF462616u, // deep navy
        0xFFA0B6C6u, // heritage cream
        0xFF201E1Cu, // satin black
        0xFF2E4424u, // racing green
        0xFF341A40u, // dark claret-plum
        0xFF564430u, // Georgian slate-blue
        0xFF1E2B3Eu, // dark mahogany
        0xFF42401Eu  // deep coastal teal
    );
    uint base_i = hash(f_seed ^ 0x51a7u) % 10u;
    uint stride = 1u + (hash(f_seed ^ 0x93c1u) % 3u) * 2u; // 1, 3, or 5 -> check coprime below
    if (stride == 5u) stride = 7u;                         // 1, 3, 7 all coprime to 10
    uint idx = (base_i + k * stride) % 10u;
    // Also ensure k==1 never accidentally matches orig_paint's hue family
    uint c = kPal[idx];
    if (mod_ == 37u && idx == 3u) c = kPal[(idx + 1u) % 10u]; // timber_shop keeps dark heritage wood
    if (k == 1u && c == orig_paint) c = kPal[(idx + 3u) % 10u];
    return c;
}
)GLSL"

#define CITY_SHOPS2_SURFACE R"GLSL(
// Sample a sub-rectangle of shops2_sheet (tColour layer size[12].z).
// px_box = vec4(x0, y0, x1, y1) in 1024-px PIL coords (y0 top, y1 bottom).
vec4 shops2_sample(vec4 px_box, vec2 q, float pad_px) {
    float layer = size[12].z;
    if (layer < 0. || F.count.w == 0u) return vec4(0.);
    vec2 lo = (px_box.xy + pad_px) / 1024.;
    vec2 hi = (px_box.zw - pad_px) / 1024.;
    vec2 uv = vec2(mix(lo.x, hi.x, clamp(q.x, 0., 1.)), mix(hi.y, lo.y, clamp(q.y, 0., 1.)));
    return texture(tColour, vec3(uv.x, uv.y, layer));
}

// Weathering on awning canvas (fabric): faded stripes, water-stain tide marks, rain darkening.
void shops2_fabric_weather(vec3 wp, vec3 flat_n, inout Surf s) {
    float seed_f = float(v_seed & 1023u) * .37;
    float along = v_tex.x * .0022;
    float across = v_tex.z * .0022;
    float n1 = noise(vec2(along * 1.4 + seed_f, across * 1.6 - seed_f * .7));
    float n2 = noise(vec2(along * 4.8 - seed_f, across * 5.2 + seed_f));
    float n3 = noise(vec2(along * 16.0, across * 16.0));
    // Sun-fading strongest on top face of canvas (upward facing)
    float sun_top = smoothstep(.10, .72, flat_n.y);
    float fade = (.14 + .20 * n1) * (.45 + .55 * sun_top);
    float lum = dot(s.c, vec3(.299, .587, .114));
    s.c = mix(s.c, vec3(lum * .92 + .045, lum * .90 + .042, lum * .84 + .035), fade);
    // Subtle brownish-grey water-stain tide marks in sagged bays & near hem
    float stain_p = noise(vec2(along * 2.1 + seed_f * 1.3, across * 2.4 + 4.1)) * .62 + n2 * .38;
    float ring = smoothstep(.58, .74, stain_p) * (1. - .35 * smoothstep(.78, .92, stain_p));
    float stain = ring * (.28 + .42 * sun_top + .30 * smoothstep(.75, .15, abs(flat_n.y)));
    s.c = mix(s.c, s.c * vec3(.72, .68, .58), stain * .52);
    // Canvas weave micro-roughness & subtle cloth crease shading
    s.c *= .92 + .14 * n3;
    s.rough = clamp(.86 + .10 * n2 - .12 * F.wet.y, .58, .98);
}

// Shopfront painted wood: satin brush sheen, scuffed foot kickboard, and Victorian glazed pub tiles.
void shops2_front_wood(vec3 wp, vec3 flat_n, uint seed, vec2 loc_uv, inout Surf s) {
    float ly = loc_uv.y - 100.0; // local height above ground in city units (434 u = 1 m)
    float ux = loc_uv.x; // 0..1 across the bay width
    int tr = trade_of(seed);
    bool is_pub = (tr == 5);
    float grain = noise(vec2(v_tex.x * .14, v_tex.y * .018)) * .65 + noise(vec2(v_tex.x * .42, v_tex.y * .06)) * .35;
    float wear_n = noise(vec2(v_tex.x * .022 + float(seed & 255u), ly * .045));
    float scuff_n = noise(vec2(v_tex.x * .085 - float(seed & 127u), ly * .11));
    // Authentic satin painted joinery sheen (not matte plastic)
    s.c *= .93 + .14 * grain;
    s.rough = clamp(.34 + .16 * wear_n, .22, .62);

    // Victorian glazed tiled foot on pubs (stall riser y = 24..174 u, between outer pilasters)
    if (is_pub && ly >= 22. && ly <= 176. && ux > .045 && ux < .955 && abs(flat_n.y) < .35) {
        // 15 x 7.5 cm brick-bond glazed tiles (65.1 x 32.55 u)
        float row_f = (ly - 22.) / 32.55;
        float row_i = floor(row_f);
        float col_f = (v_tex.x / 65.1) + .5 * mod(row_i, 2.);
        vec2 tf = fract(vec2(col_f, row_f));
        vec2 dist = min(tf, 1. - tf);
        float grout = 1. - smoothstep(.035, .085, min(dist.x * 1.9, dist.y));
        uint tid = hash(uint(int(floor(col_f)) + 8192) * 7919u ^ uint(int(row_i) + 1024) * 104729u ^ seed);
        float tv = rnd(tid);
        // Heritage Victorian majolica glaze palette per pub (deep bottle green / oxblood / emerald / cream band)
        uint style_t = hash(seed + 19u) % 3u;
        vec3 tile_c = style_t == 0u ? vec3(.028, .125, .062)
                    : style_t == 1u ? vec3(.165, .024, .030)
                                    : vec3(.022, .088, .092);
        bool border_row = (row_i < .5 || ly > 152.);
        if (border_row) tile_c = style_t == 1u ? vec3(.032, .028, .025) : vec3(.42, .38, .28);
        tile_c *= .84 + .32 * tv;
        // Slightly pillowed hand-pressed ceramic normal
        vec2 bev = (tf - .5) * 2.;
        vec2 p_n = sign(bev) * smoothstep(.58, .96, abs(bev)) * .28;
        s.n = normalize(s.n + vec3(p_n.x, p_n.y, 0.));
        s.c = mix(tile_c, vec3(.085, .082, .076), grout * .88);
        s.rough = mix(.14 + .08 * tv, .92, grout);
        s.ao *= 1. - .32 * grout;
        // Ground splash grime along bottom 14 cm of pub tiles
        float splash = (1. - smoothstep(14., 66. + 22. * wear_n, ly)) * (.55 + .45 * scuff_n);
        s.c *= 1. - .38 * splash;
        s.rough = mix(s.rough, .72, splash * .55);
        return;
    }

    // Scuffed foot on painted wooden shop stall risers & pilaster bases (lowest 38 cm)
    if (ly < 178.) {
        float low = 1. - smoothstep(12., 125. + 35. * wear_n, ly);
        float kick = (1. - smoothstep(6., 58., ly)) * smoothstep(.40, .74, wear_n * .55 + scuff_n * .45);
        // Chipped paint spots right along the bottom rail exposing pale primer / bare greyed timber
        float chip = (1. - smoothstep(4., 46., ly)) * smoothstep(.64, .80, scuff_n * .65 + wear_n * .35);
        vec3 scuff_col = mix(vec3(.16, .14, .11), vec3(.34, .32, .27), smoothstep(.68, .85, scuff_n));
        s.c *= 1. - .34 * low * (.5 + .5 * wear_n);
        s.c = mix(s.c, scuff_col, clamp(kick * .45 + chip * .78, 0., .82));
        s.rough = mix(s.rough, .84, clamp(low * .55 + kick * .45 + chip * .5, 0., .92));
        s.ao *= 1. - .22 * low;
    }
}

// Raised gilt & 1980s plastic fascia lettering shading (M_SIGN).
void shops2_sign_shade(uint k, vec2 uv, vec3 tint, vec3 rel, inout Surf s) {
    vec2 suv = (vec2(k % 4u, k / 4u) + clamp(vec2(uv.x, 1. - uv.y), .01, .99)) / vec2(4., 16.);
    vec4 t = F.count.w != 0u ? texture(tSigns, suv, -.55) : vec4(1., 1., 1., 0.);
    if (t.a < .26) {
        if (v_kind == 2u) discard;
        s.c = tint * .6;
        return;
    }
    bool is_80s = (k == 26u || k == 36u || k == 44u);
    float bg_lum = dot(tint, vec3(.299, .587, .114));
    vec3 col = t.rgb;
    float letter_lum = dot(col, vec3(.299, .587, .114));
    // Dark painted serif letters on pale cream shopfronts for crisp contrast (preserving extruded dark side)
    if (!is_80s && bg_lum > .30) {
        col = mix(vec3(.022, .026, .022), vec3(.045, .085, .055), smoothstep(.08, .45, letter_lum));
        s.metal = .05;
        s.rough = .34;
    } else if (is_80s) {
        // Glossy 1980s moulded acrylic letters
        s.metal = .02;
        s.rough = .15;
    } else {
        // Tarnished gilt / painted serif letters: metallic glint on bright gold face, matte on dark extruded side
        float gilt_face = smoothstep(.18, .48, letter_lum) * smoothstep(.02, .14, col.r - col.b);
        s.metal = mix(.08, .58, gilt_face);
        s.rough = mix(.56, .26, gilt_face);
    }
    s.c = col;
    int tr = kTrades[k];
    float h24 = F.hour.w < 12. ? F.hour.w + 24. : F.hour.w;
    float close_s = tr == 5 ? 23.3 : tr == 2 ? 22.1 : 21.0;
    float sign_on = mix(.12, 1., (1. - smoothstep(close_s - .1, close_s + .3, h24)) + smoothstep(30.8, 31.6, h24));
    if (F.cells.z > 0.) {
        float a = rnd(v_seed+17u), c = rnd(v_seed+47u);
        bool late = tr == 5 || shopPage[k] == 6 || shopPage[k] == 20;
        float open_ = tr == 5 ? 11. : 7.+2.*c, close_ = late ? 23. : 17.+2.*a;
        sign_on = mix(sign_on,step(open_,F.hour.w)*step(F.hour.w,close_),F.cells.z);
    }
    // Subtle swan-neck downlight pool on fascia letters at night (stronger near top-center, not flat neon)
    float pool = .68 + .52 * smoothstep(.15, .92, uv.y) * (.75 + .25 * cos((uv.x - .5) * 6.283));
    s.emit = col * step(.26, t.a) * display_light() * (is_80s ? .95 : .68) * pool * clamp(sign_on, .12*(1.-F.cells.z), 1.);
}

// Shop glass enhancements: frosted etched lower pub panes, corner stickers, OPEN/CLOSED card,
// occasional interior sale banners, hand-height fingerprints, and real Fresnel opposite-street + sky reflection.
void shops2_glass(vec2 at, vec2 pane_sz, vec3 rel, vec3 v, vec3 d, vec3 n, uint seed, int kind,
                  vec3 tint, float lit_, inout vec3 inside, inout vec3 mirror, inout float f) {
    uint sign_id = hash(seed) % 64u;
    float a = rnd(seed + 17u), b = rnd(seed + 31u), c = rnd(seed + 47u);
    bool pub = (kind == 5);
    bool door_pane = (v_kind == 2u && v_tex.z < -100.);
    bool side_return = (v_kind == 2u && abs(v_n.x) > .75);

    // 1. Pub frosted / etched lower panes (lower 45% of pub windows, restored for 124-layer street.tex!)
    float frost = 0.;
    if (pub && !door_pane && at.y > .09 && at.y < .47) {
        float up = clamp((at.y - .09) / .38, 0., 1.);
        // Victorian etched double border and diamond lattice clear lines
        vec2 box_p = abs(vec2(fract(at.x * 3.), up) - .5) * 2.;
        float b_outer = step(.84, max(box_p.x, box_p.y)) * step(max(box_p.x, box_p.y), .90);
        float b_inner = step(.72, max(box_p.x, box_p.y)) * step(max(box_p.x, box_p.y), .76);
        vec2 dp = abs(fract(vec2(at.x * pane_sz.x + at.y * pane_sz.y, at.x * pane_sz.x - at.y * pane_sz.y) / 96.) - .5);
        float diamond = step(min(dp.x, dp.y), .036) * step(max(box_p.x, box_p.y), .70);
        float etched_clear = max(max(b_outer, b_inner), diamond);
        float grain_f = .88 + .24 * noise(at * pane_sz * .045);
        vec3 warm_pub = mix(vec3(.24, .22, .19) * (1. - .82 * F.hour.x), vec3(.95, .64, .28) * (.55 + .55 * lit_), F.hour.z);
        vec3 frost_c = (inside * .42 + warm_pub * .68) * grain_f * (.85 + .15 * up);
        frost = (1. - .68 * etched_clear) * smoothstep(.09, .105, at.y) * (1. - smoothstep(.455, .47, at.y));
        inside = mix(inside, frost_c, frost * .84);
    }

    // 2. Interior SALE banner here and there (~11% of non-pub, non-office retail shops, framed cleanly inside center pane)
    if (!pub && kind != 4 && kind != 26 && !door_pane && !side_return && size[12].z >= 0.) {
        if (rnd(seed + 191u) < .11) {
            vec2 b_q = (at - vec2(.38, .585)) / vec2(.24, .058);
            if (all(greaterThan(b_q, vec2(0.))) && all(lessThan(b_q, vec2(1.)))) {
                uint bi = hash(seed + 193u) % 4u;
                vec4 b_px = vec4(512., 768. + float(bi) * 64., 1024., 832. + float(bi) * 64.);
                vec4 ban = shops2_sample(b_px, b_q, 3.);
                // Realistic interior-lit paper (never neon bright at night)
                float b_lit = (1. - F.hour.x) * .56 + lit_ * (.22 + .30 * F.hour.z);
                inside = mix(inside, ban.rgb * b_lit, ban.a * .92);
            }
        }
    }

    // 3. OPEN / CLOSED hanging door card by the hour (matching behindPane's exact opening-hours rule)
    if (door_pane && size[12].z >= 0.) {
        // Door upper glass UV in _recess() spans x in [0.55..0.90], y in [0.15..0.60]
        bool late = pub || sign_id == 6u || sign_id == 12u || sign_id == 26u || sign_id == 54u;
        float hr = F.hour.w;
        bool is_shut = (hr < (pub ? 11. : 7. + 2. * c) || hr > (late ? 23. : 17. + 2. * a));
        // Thin hanging cord above card
        float cx = .725;
        if (abs(at.x - cx) < .0028 && at.y > .455 && at.y < .545) {
            inside = mix(inside, vec3(.14, .11, .06) * (.35 + .65 * (1. - F.hour.x)), .85);
        }
        vec2 c_q = (at - vec2(.635, .375)) / vec2(.18, .085);
        if (all(greaterThan(c_q, vec2(0.))) && all(lessThan(c_q, vec2(1.)))) {
            vec4 c_px = is_shut ? vec4(256., 768., 512., 896.) : vec4(0., 768., 256., 896.);
            vec4 card = shops2_sample(c_px, c_q, 4.);
            float c_lit = (1. - F.hour.x) * .72 + (.28 + .65 * lit_) * F.hour.z;
            inside = mix(inside, card.rgb * c_lit, card.a * .96);
        }
    }

    // 4. Real Fresnel reflection of the opposite street & sky at flat angles, clear goods straight on
    float ndv = clamp(dot(-v, n), 0., 1.);
    f = 0.042 + 0.90 * pow(1. - ndv, 3.15);
    f *= (1. - .38 * frost); // frosted panes reflect slightly softer

    vec3 r = reflect(v, n);
    vec3 wp = F.cam.xyz + rel;
    if (F.field.w > 0. && !abroad(wp) && length(rel) < 68000.) {
        vec4 ssr = glimpsed(rel, n, r, .035);
        vec3 far_m = mirrored(wp, n, r);
        // Lift grazing sky & opposite-street reflection contrast for photographic float glass
        far_m *= mix(1.20, .88, F.hour.x);
        mirror = mix(far_m, ssr.rgb, ssr.a * .88);
    }
    // Crisp sun specular & wet-night lamp glints on large shop panes
    float sun_g = pow(max(dot(r, F.sun.xyz), 0.), 420.) * F.sun.w * (1. - grey());
    if (sun_g > .005) mirror += vec3(1., .92, .78) * sun_g * 2.2 * sunlight(rel, n);
    if (burning > .05) {
        vec3 lsh;
        lamps_at(wp, n, -v, .08, lsh);
        mirror += lsh * .38;
    }

    // 5. Subtle fingerprints & hand-height glass smudges close up (< 9 m)
    float dist = length(rel);
    if (dist < 4000.) {
        float near_k = 1. - smoothstep(1400., 4000., dist);
        float hand_band = smoothstep(.14, .28, at.y) * (1. - smoothstep(.42, .56, at.y));
        float edge_prox = door_pane ? 1. : smoothstep(.35, .04, min(at.x, 1. - at.x));
        vec2 fp = at * pane_sz * .022;
        float sm = smoothstep(.62, .88, noise(fp + vec2(a * 17., b * 13.)) * .6 + noise(fp * 2.7 + 4.1) * .4);
        float smudge = sm * hand_band * (.35 + .65 * edge_prox) * near_k;
        vec3 dust_c = mix(vec3(.22, .23, .24), vec3(.14, .11, .08), F.hour.x);
        inside = mix(inside, dust_c, smudge * .14);
        f = mix(f, max(f, .18), smudge * .35);
    }

    // 6. Stickers low in the corner of the outer pane (~74% of shop bays)
    if (!side_return && !door_pane && size[12].z >= 0. && rnd(seed + 173u) < .74) {
        bool right_c = rnd(seed + 179u) > .48;
        vec2 s_orig = vec2(right_c ? .76 : .055, .115);
        vec2 s_q = (at - s_orig) / vec2(.185, .105);
        if (all(greaterThan(s_q, vec2(0.))) && all(lessThan(s_q, vec2(1.)))) {
            vec4 s_px = rnd(seed + 181u) < .5 ? vec4(0., 896., 256., 1024.) : vec4(256., 896., 512., 1024.);
            vec4 st = shops2_sample(s_px, s_q, 4.);
            float s_lit = (1. - F.hour.x) * .78 + (.22 + .45 * lit_) * F.hour.z;
            // Stickers sit on the outer glass face, reducing local mirror over the sticker ink
            inside = mix(inside, st.rgb * s_lit, st.a * .95);
            f *= (1. - .72 * st.a);
        }
    }
}
)GLSL"
