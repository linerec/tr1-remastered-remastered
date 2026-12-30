// Round 5 Big Things: glass office towers & lobbies, cranes/straddles, ship hull & containers,
// concrete quay apron & yards, warehouse brick lettering & soot, and copper-dome verdigris streaks.
// Included by city_shaders.h. Pure ASCII, LF line endings, chunked raw string literals.
#define CITY_BIG2_GLASS R"GLSL(
// ------------------------------------------------------------------------------------------------- Glass towers & corporate lobbies
// Per-pane 1.4 x 2.4 m flat tilt (0.15-0.45 deg), grazing mirror vs straight-on 3D office interior
// (ceiling light strips, varied Venetian blinds, desks/people silhouettes, hour-based night schedule).
bool big2_office_glass(vec2 at, vec2 size, vec3 rel, vec3 v, vec3 d, vec3 pane,
                       uint seed, bool shop, int kind, vec3 raw_tint,
                       inout vec3 n, inout vec3 inside, inout vec3 mirror, inout float f, inout vec3 tint) {
    bool is_office = !shop && raw_tint.x < 0.;
    bool is_lobby_g = shop && kind == 26;
    if (!is_office && !is_lobby_g) return false;

    vec3 wp = F.cam.xyz + rel;
    float dist = length(rel);

    // 0. Cast-iron industrial warehouse windows (MILL_WINDOW & multi-storey brick works halls):
    // Dusty grimy dark panes, dim timber/crate interior, occasional warm work-lamp glow, never bright skyscraper gloss!
    bool is_mill_w = is_office && ((abs(raw_tint.x + .214) < .018 && abs(raw_tint.y + .264) < .018 && abs(raw_tint.z + .286) < .018)
                                || (abs(raw_tint.x + .20) < .008 && abs(raw_tint.y + .23) < .008 && abs(raw_tint.z + .24) < .008));
    if (is_mill_w) {
        vec2 g_pane = floor(clamp(at, 0., .999) * vec2(4., 4.));
        uint mpid = hash(seed ^ uint(g_pane.x) * 7919u ^ uint(g_pane.y) * 104729u);
        vec2 mwob = (vec2(rnd(mpid + 2u), rnd(mpid + 5u)) - .5) * .018;
        n = normalize(to_world(pane + vec3(mwob, 0.)));
        vec3 r = reflect(v, n);
        float ndv = clamp(dot(-v, n), 0., 1.);
        float dust = .42 + .42 * noise(wp.xz * .022 + wp.yy * .026 + float(seed & 255u));
        float grime_e = 1. - smoothstep(.02, .22, min(min(at.x, 1. - at.x), min(at.y, 1. - at.y)));
        f = clamp((.07 + .52 * pow(1. - ndv, 3.4)) * (1. - .42 * dust) * (1. - .35 * grime_e), .04, .58);
        // Dim dusty industrial warehouse interior behind iron glazing bars
        float day_k = (1. - F.hour.x) * .20;
        float h24 = F.hour.w < 12. ? F.hour.w + 24. : F.hour.w;
        float work_l = step(.72, rnd(seed + 19u)) * F.hour.z * (1. - smoothstep(21.5, 22.5, h24));
        vec3 dim_in = mix(vec3(.042, .038, .032), vec3(.11, .095, .078), dust * .65 + grime_e * .35) * (day_k + .18);
        dim_in += vec3(1.0, .74, .38) * work_l * (.35 + .45 * smoothstep(.2, .85, at.y));
        vec3 sky_r = mix(vec3(.08, .08, .075) * (1. - .82 * F.hour.x), heavens(r) * .68, smoothstep(.05, .28, r.y));
        if (F.field.w > 0. && !abroad(wp) && dist < 48000.) sky_r = mix(sky_r, mirrored(wp, n, r) * .65, .55);
        mirror = mix(sky_r, vec3(.14, .13, .11) * (1. - .8 * F.hour.x), dust * .45);
        inside = dim_in;
        tint = vec3(.78, .80, .76);
        return true;
    }

    // 1. Corporate ground-floor office tower lobby (replaces shop bookcases & OPEN signs on kind == 26).
    if (is_lobby_g) {
        // Subtle per-pane glass flatness break across 3 wide lobby bays
        float nb = max(2., floor(size.x / (1.35 * 434.) + .3));
        uint lpid = hash(seed ^ uint(floor(clamp(at.x, 0., .999) * nb) + 1.) * 7919u);
        vec2 tilt_l = (vec2(rnd(lpid + 3u), rnd(lpid + 9u)) - .5) * .0065;
        n = normalize(to_world(pane + vec3(tilt_l, 0.)));
        vec3 r = reflect(v, n);
        float ndv = clamp(dot(-v, n), 0., 1.);
        f = clamp(.10 + .82 * pow(1. - ndv, 3.2), .10, .92);

        // Project ray into a deep 5.5 m marble-and-steel office reception hall
        vec2 ray = d.xy / max(.06, -d.z);
        vec2 p = (at - vec2(.5, .0)) * size;
        float depth = 2400.;
        float ceil_y = size.y * .92;
        float t_ceil = ray.y > .001 ? (ceil_y - p.y) / ray.y : 1e6;
        float t_flr = ray.y < -.001 ? (0. - p.y) / ray.y : 1e6;
        float t_hit = min(depth, min(max(t_ceil, 0.), max(t_flr, 0.)));
        vec2 hit_xy = p + ray * t_hit;

        float h24 = F.hour.w < 12. ? F.hour.w + 24. : F.hour.w;
        float open_lob = clamp(1. - smoothstep(23.5, 24.5, h24) + smoothstep(30.0, 31.0, h24), .28, 1.);
        float amb = mix(.52, .12, F.hour.x) + open_lob * (.34 + .52 * F.hour.z);
        vec3 warm_l = vec3(1.0, .86, .64);
        vec3 lob_c = vec3(.22, .21, .19);

        if (t_hit == t_ceil && t_ceil < depth) {
            // Coffered acoustic lobby ceiling with warm recessed halogen downlights
            vec2 cg = fract(vec2(hit_xy.x, t_hit) / 560.) - .5;
            float downlight = smoothstep(.18, .05, length(cg));
            float coffer = smoothstep(.42, .48, max(abs(cg.x), abs(cg.y)));
            lob_c = mix(vec3(.28, .27, .25), vec3(.14, .14, .13), coffer) * amb;
            lob_c += warm_l * downlight * (1.25 + 1.15 * F.hour.z) * open_lob;
        } else if (t_hit == t_flr && t_flr < depth) {
            // Polished pale granite & stone lobby floor reflecting ceiling downlights
            vec2 fg = fract(vec2(hit_xy.x, t_hit) / 480.);
            float seam = 1. - smoothstep(.0, .035, min(min(fg.x, 1. - fg.x), min(fg.y, 1. - fg.y)));
            float sheen = smoothstep(.22, .05, length(fract(vec2(hit_xy.x, t_hit) / 560.) - .5));
            lob_c = mix(vec3(.24, .23, .21), vec3(.10, .10, .10), seam * .65) * amb;
            lob_c += warm_l * sheen * .45 * open_lob;
        } else {
            // Back marble & timber reception wall, lift doors & illuminated directory wall
            float wx = hit_xy.x / 434., wy = hit_xy.y / 434.;
            float pan = smoothstep(.04, .09, abs(fract(wx * .85) - .5));
            vec3 stone_w = mix(vec3(.26, .24, .21), vec3(.18, .17, .16), 1. - pan);
            // Warm backlit feature wall band + brushed steel lift doors
            float lift = step(.35, fract(wx * .28)) * step(wy, 2.35);
            stone_w = mix(stone_w, vec3(.22, .24, .26), lift * .75);
            float coving = smoothstep(2.9, 3.6, wy) * (1. - smoothstep(3.8, 4.4, wy));
            lob_c = stone_w * amb * (.65 + .35 * smoothstep(.0, 2.5, wy));
            lob_c += warm_l * coving * .75 * open_lob;
        }
        // Mid-ground reception desk & indoor potted ficus silhouette at z = -1.6 m
        float t_mid = 700.;
        if (t_hit > t_mid) {
            vec2 mp = (p + ray * t_mid) / 434.;
            float desk = step(abs(mp.x), 1.45) * step(mp.y, 1.05) * step(.02, mp.y);
            if (desk > .5) {
                float dtop = smoothstep(.92, 1.04, mp.y);
                lob_c = mix(vec3(.09, .08, .07), vec3(.24, .22, .20), dtop) * amb;
            }
            // Subtle reception monitor / desk lamp glow
            float lamp_d = exp(-dot(mp - vec2(.55, 1.25), mp - vec2(.55, 1.25)) * 6.5);
            lob_c += warm_l * lamp_d * .65 * open_lob;
        }

        // Reflections of street & sky
        vec3 street_r = mix(vec3(.11, .105, .10), vec3(.012, .012, .016), F.hour.x);
        float roof_r = .14 + .12 * noise(vec2(atan(r.x, r.z) * 8., 3.));
        mirror = mix(street_r, heavens(r), smoothstep(roof_r - .05, roof_r + .05, r.y));
        if (F.field.w > 0. && !abroad(wp) && dist < 60000.) {
            vec4 ssr_r = glimpsed(rel, n, r, .04);
            vec3 mr = ssr_r.a > .98 ? ssr_r.rgb : mirrored(wp, n, r);
            mirror = mix(mr, ssr_r.rgb, ssr_r.a);
        }
        inside = lob_c;
        tint = vec3(.90, .94, .96);
        return true;
    }

    // 2. Upper curtain-wall office tower glass (1.4 x 2.4 m panes with proud 8 cm mullions)
)GLSL" R"GLSL(
    // Match exact 2-pane subdivision of upgraded glass_a/glass_b/glass_fin/glass_dark modules
    float pane_w_m = size.x / 434.;
    float nx = size.x > 820. ? 2. : 1.;
    vec2 cell_uv = clamp(at, 0., .999);
    float px_f = cell_uv.x * nx;
    int px_i = int(floor(px_f));
    vec2 pane_uv = vec2(fract(px_f), cell_uv.y);

    // Per-pane deterministic hash & tower/floor/column IDs for realistic night lighting
    uint pid = hash(seed ^ uint(px_i + 17) * 2654435761u);
    float r0 = rnd(pid + 1u), r1 = rnd(pid + 7u), r2 = rnd(pid + 19u), r3 = rnd(pid + 37u);

    // Every single 1.4 x 2.4 m pane tilted by its own 0.25 to 0.65 deg (0.0046..0.0122 rad)
    // so reflected sky, clouds, and neighbouring houses step crisply from pane to pane!
    vec2 dir_t = normalize(vec2(r0 - .5, r1 - .5) + vec2(1e-4, 0.));
    float ang_t = mix(.0050, .0124, r2);
    // Subtle per-pane glass flatness & slight reflectance step so neighbouring panes break reflections cleanly
    vec2 bow = (pane_uv - .5) * .0028;
    n = normalize(to_world(pane + vec3(dir_t * ang_t + bow, 0.)));

    vec3 r = reflect(v, n);
    float ndv = clamp(dot(-v, n), 0., 1.);
    // Dark blue-grey coated office glazing: near-mirror at grazing angles, clear look-in straight on!
    float pane_f_var = .94 + .12 * r3;
    f = clamp((.13 + .83 * pow(1. - ndv, 2.25)) * pane_f_var, .12, .96);

    // Tower cluster, floor index (every ~3.54 m), and vertical core column
    int flr_i = int(floor((wp.y - 1800.) / 1536.));
    int twr_x = int(floor(wp.x / (18. * S)));
    int twr_z = int(floor(wp.z / (18. * S)));
    uint twr_h = hash(uint(twr_x + 512) * 7919u ^ uint(twr_z + 512) * 104729u);
    uint flr_h = hash(twr_h ^ uint(flr_i + 128) * 2246822519u);
    float flr_r = rnd(flr_h + 3u);
    float flr_r2 = rnd(flr_h + 11u);
    // Suite grouping (3-5 adjacent panes share one office light switch)
    float along_w = (abs(n.x) > abs(n.z) ? wp.z : wp.x) / (4.8 * 434.);
    uint suite_h = hash(flr_h ^ uint(int(floor(along_w)) + 2048) * 3266489917u);
    float suite_r = rnd(suite_h + 5u);

    // Hour-driven office lighting schedule:
    // By day: ~72% of floors have visible ceiling light strips, ~28% dark/vacant.
    // Evening/Night: most floors dark, 1-2 working-late floors, 1 bright cleaners' floor, 1 continuous stairwell core!
    float h24 = F.hour.w < 12. ? F.hour.w + 24. : F.hour.w;
    int clean_flr1 = 2 + int(twr_h % 7u);
    int clean_flr2 = 10 + int((twr_h >> 4) % 7u);
    bool is_cleaners = (flr_i == clean_flr1) || (flr_i == clean_flr2 && (twr_h & 1u) == 0u);
    // Stairwell core: one narrow vertical strip per tower face
    float stair_pos = fract(along_w * .17 + rnd(twr_h + 23u));
    bool is_stair = stair_pos < .095;

    float lit_office = 0.;
    float is_night_mix = smoothstep(.18, .55, F.hour.z);
    float day_occ = (flr_r < .24) ? 0. : (suite_r < .18 ? .10 : 1.0);
    float night_occ = 0.;
    if (is_stair) {
        night_occ = .78;
    } else if (is_cleaners && h24 >= 18.0 && h24 <= 27.5) {
        // Bright cleaners' floor: almost every ceiling strip blazing across the whole floor
        night_occ = (r3 < .92) ? 1.15 : .25;
    } else {
        // Working late floors fade out floor-by-floor between 18:30 and 23:30
        float leave_h = 18.2 + 5.2 * flr_r2 + 1.4 * suite_r;
        float late_work = (1. - smoothstep(leave_h - .2, leave_h + .3, h24)) * step(.44, flr_r) * step(.32, suite_r);
        // Security/server room night light (~4%)
        float sec_l = step(.96, suite_r) * .30;
        night_occ = max(late_work * (.82 + .28 * r3), sec_l);
        // Early morning arrival (06:45..08:30)
        if (h24 > 30.5) night_occ = max(night_occ, step(.55, flr_r) * smoothstep(30.6, 32.0, h24));
    }
    lit_office = mix(day_occ, night_occ, is_night_mix);

    // 3. Recessed 3D office interior behind the pane (zero loops!)
)GLSL" R"GLSL(
    // Pane vision height ~2.4 m; local y = 0 at sill, 1 at soffit
    float vis_y0 = .24;
    float py_v = clamp((pane_uv.y - vis_y0) / (1. - vis_y0), 0., 1.);
    vec2 p_loc = vec2((pane_uv.x - .5) * (pane_w_m / nx), py_v * 2.45);
    vec2 ray_m = d.xy / max(.08, -d.z);
    float depth_m = 4.4;
    float ceil_m = 2.55;
    float flr_m = -.55;
    float t_c = ray_m.y > .001 ? (ceil_m - p_loc.y) / ray_m.y : 1e6;
    float t_f = ray_m.y < -.001 ? (flr_m - p_loc.y) / ray_m.y : 1e6;
    float t_h = min(depth_m, min(max(t_c, 0.), max(t_f, 0.)));
    vec2 h_xy = p_loc + ray_m * t_h;

    // Office palette: cool 4000K fluorescent tubes, warm-amber stairwell, deep cool shadow when unlit
    vec3 tube_col = is_stair ? vec3(1.00, .82, .52) : mix(vec3(.88, .95, 1.00), vec3(1.00, .93, .82), flr_r * .45);
    float day_in = (1. - F.hour.x) * .28 * (1. - .35 * grey());
    vec3 room_c = vec3(.024, .030, .036) * (1. - .7 * F.hour.x);

    if (t_h == t_c && t_c < depth_m) {
        // Suspended acoustic ceiling grid with bright recessed fluorescent light strips!
        float z_c = t_h;
        vec2 cg = vec2(fract(h_xy.x * .72 + .25), fract(z_c * .52 + .15));
        float grid_l = smoothstep(.04, .01, min(min(cg.x, 1. - cg.x), min(cg.y, 1. - cg.y)));
        float strip_x = smoothstep(.18, .24, cg.x) * (1. - smoothstep(.76, .82, cg.x));
        float strip_z = smoothstep(.34, .40, cg.y) * (1. - smoothstep(.60, .66, cg.y));
        float strip = strip_x * strip_z;
        vec3 tile_c = vec3(.28, .30, .31) * (1. - .30 * grid_l);
        float ceil_light = day_in * .75 + lit_office * (.48 + .42 * F.hour.z);
        room_c = tile_c * ceil_light;
        // Glowing fluorescent strip tubes clearly readable from 8 m to 120 m!
        room_c += tube_col * strip * lit_office * mix(1.15, 2.35, is_night_mix);
        if (lit_office < .05) room_c = mix(room_c, vec3(.05, .06, .07) * (1. - .8 * F.hour.x), strip);
    } else if (t_h == t_f && t_f < depth_m) {
        // Office carpet & floor under desks
        vec3 carp = mix(vec3(.07, .08, .095), vec3(.10, .09, .08), flr_r);
        room_c = carp * (day_in * .45 + lit_office * .34);
    } else {
        // Back wall, stair flights, or partition wall with pinboards / doors
        if (is_stair) {
            float diag = fract(h_xy.x * .55 + h_xy.y * .45);
            float flight = smoothstep(.42, .48, diag) * (1. - smoothstep(.72, .78, diag));
            room_c = mix(vec3(.24, .22, .19), vec3(.09, .09, .10), flight * .65) * (day_in * .5 + lit_office * .88) * tube_col;
        } else {
            float part_x = smoothstep(.04, .08, abs(fract(h_xy.x * .38 + flr_r) - .5));
            vec3 wall_c = mix(vec3(.24, .25, .24), vec3(.14, .15, .16), 1. - part_x);
            float grad_y = .55 + .45 * smoothstep(-.2, 2.4, h_xy.y);
            room_c = wall_c * grad_y * (day_in * .65 + lit_office * mix(.52, .85, is_night_mix)) * mix(vec3(1.), tube_col, .55);
        }
    }

    // Mid-plane office desks, beige 1997 CRT monitors & occasional seated/standing people shapes (z = -1.4 m)
    float t_desk = 1.45;
    if (!is_stair && t_h > t_desk) {
        vec2 dp = p_loc + ray_m * t_desk;
        // Desk top around y = 0.22..0.42 m above window sill (sill ~0.85 m, wait desk at sill level ~0.0..0.28 m)
        float desk_band = smoothstep(.32, .26, dp.y) * step(-.45, dp.y);
        if (desk_band > .01) {
            vec3 desk_c = mix(vec3(.18, .15, .12), vec3(.12, .13, .14), r1) * (day_in * .6 + lit_office * .55);
            room_c = mix(room_c, desk_c, desk_band * .88);
        }
        // Boxy CRT monitor + subtle blue-green screen glow on ~55% of desks
        if (r0 < .58) {
            vec2 mp = dp - vec2((r1 - .5) * .55, .44);
            float mon = step(abs(mp.x), .19) * step(abs(mp.y), .16);
            if (mon > .5) {
                vec3 crt = vec3(.22, .21, .19) * (day_in * .5 + lit_office * .5);
                if (lit_office > .2 && abs(mp.x) < .14 && abs(mp.y) < .11)
                    crt = mix(crt, vec3(.22, .45, .58) * .65, .65);
                room_c = crt;
            }
        }
        // Occasional seated/standing person silhouette in ~24% of lit daytime / late-working panes
        if (r2 < .24 && (lit_office > .25 || F.hour.x < .4)) {
            float px_p = (r3 - .5) * .65;
            float stand = step(.65, r1);
            float head_y = stand > .5 ? 1.12 : .80;
            float d_head = length((dp - vec2(px_p, head_y)) * vec2(1.15, .95));
            float d_body = length((dp - vec2(px_p, head_y - .46)) * vec2(.48, .28));
            float sil = max(smoothstep(.15, .10, d_head), smoothstep(.18, .12, d_body) * step(dp.y, head_y - .12));
            vec3 person_c = vec3(.045, .048, .055) * (day_in + lit_office * .35 + .15);
            room_c = mix(room_c, person_c, sil * .88);
        }
    }

    // Venetian blinds at varied drop heights per pane (0%, 20%, 40%, 65%, 88%), right behind glass!
)GLSL" R"GLSL(
    if (!is_stair) {
        float has_blind = step(.36, r1);
        float drop_h = has_blind * mix(.18, .88, r0 * r0 * .4 + r3 * .6);
        float blind_y = 1. - drop_h;
        if (py_v > blind_y) {
            // Fine horizontal blind slats (~2.5 cm pitch)
            float slat = .72 + .28 * sin(py_v * 2.45 * 220.);
            float bottom_bar = smoothstep(blind_y + .025, blind_y, py_v);
            vec3 b_col = mix(vec3(.56, .58, .57), vec3(.42, .44, .46), flr_r) * slat * (1. - .30 * bottom_bar);
            vec3 b_lit = b_col * (day_in * 1.45 + lit_office * tube_col * mix(.45, .72, is_night_mix));
            room_c = mix(room_c, b_lit, .88);
        }
    }

    // Rainwater mineral streaks running down from top transom & sill underside!
    float top_d = 1. - py_v;
    float s_n1 = noise(vec2(wp.x * .018 + wp.z * .018, wp.y * .003));
    float s_n2 = noise(vec2(wp.x * .065 - wp.z * .065, wp.y * .006));
    float edge_d = min(pane_uv.x, 1. - pane_uv.x);
    float corner_run = (1. - smoothstep(.0, .14, edge_d)) * (1. - smoothstep(.02, .52 + .28 * s_n1, top_d));
    float mid_run = smoothstep(.52, .82, s_n1 * .55 + s_n2 * .45) * (1. - smoothstep(.01, .28 + .22 * s_n2, top_d));
    float sill_grime = clamp(max(corner_run * .75, mid_run * .55), 0., .75);

    // 4. Crisp sky, clouds & neighbouring building reflections broken pane-to-pane
    vec3 street_r = mix(vec3(.090, .094, .100), vec3(.010, .011, .015), F.hour.x);
    // Procedural stepped neighbouring roofline & cloud band modulated by per-pane reflected ray r!
    float az_r = atan(r.x, r.z);
    float bldg_step = .07 + .13 * floor(noise(vec2(floor(az_r * 11.) * 1.7, 3.1)) * 4.) / 3.;
    float roofline = bldg_step + .15 * (1. - openness(wp + n * 2000.));
    vec3 sky_pane = heavens(r);
    float cloud_r = smoothstep(.42, .78, noise(vec2(az_r * 5.2, r.y * 9.5) + 2.3));
    sky_pane = mix(sky_pane, sky_pane * 1.24 + vec3(.06, .065, .07) * (1. - F.hour.x), cloud_r * .38 * smoothstep(.05, .35, r.y));
    mirror = mix(street_r, sky_pane, smoothstep(roofline - .025, roofline + .025, r.y));
    if (F.field.w > 0. && !abroad(wp) && dist < 85000.) {
        vec4 ssr_r = glimpsed(rel, n, r, .035);
        vec3 mr = ssr_r.a > .98 ? ssr_r.rgb : mirrored(wp, n, r);
        mirror = mix(mr, ssr_r.rgb, ssr_r.a);
    }
    // Slight pane-to-pane brightness step from thermal-tempered glass tilt & coating
    mirror *= .93 + .14 * r0;
    // Subtle rainwater streak film dulls specular reflection slightly at top of pane
    mirror = mix(mirror, vec3(.14, .14, .13) * (1. - .82 * F.hour.x), sill_grime * .38);
    f *= (1. - sill_grime * .22);

    // Architectural dark blue-grey coated glass tint (never muddy brown!)
    vec3 base_glass = vec3(.58, .70, .79);
    vec3 tower_bias = clamp(-raw_tint * 1.15 + .50, .58, 1.0);
    tint = mix(base_glass, base_glass * tower_bias * 1.18, .48);
    inside = room_c * (1. - sill_grime * .35);
    return true;
}
)GLSL"

#define CITY_BIG2_SURFACE R"GLSL(
// ------------------------------------------------------------------------------------------------- Concrete quay apron & yards (view 11 left, view 12 right)
void big2_port_apron(vec3 wp, vec3 rel, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind != 0u || flat_n.y < .85) return;
    // Never touch road carriageways (roads have m == 29 asphalt or v_uv.y in [-7.5..-0.25] or [>0.25]).
    bool no_road_mark = (abs(v_uv.y) < .25 || v_uv.y < -7.5);
    bool is_conc = (m == 15u || m == 17u) && wp.x > 350. * S && wp.z > 245. * S && wp.z < 425. * S;
    bool is_yard = (m == 30u && no_road_mark) && wp.x > 372. * S && wp.x < 485. * S && wp.z > 325. * S && wp.z < 425. * S;
    if (!is_conc && !is_yard) return;

    // Align 4 x 4 m poured concrete slabs with the port quay angle (9 deg).
    float ca = .9877, sa = .1564;
    vec2 xm = vec2(wp.x * ca + wp.z * sa, -wp.x * sa + wp.z * ca) / 434.;
    vec2 q = xm / 4.0;
    vec2 sid = floor(q), f = fract(q);
    uint sh = hash(uint(int(sid.x) + 4096) * 7919u ^ uint(int(sid.y) + 4096) * 104729u);
    float slab_tone = .85 + .22 * rnd(sh) - .06 * noise(wp.xz * .0014);
    float grit = noise(wp.xz * .038) * .6 + noise(wp.xz * .14) * .4;
    float lum = dot(s.c, vec3(.30, .55, .15));
    vec3 conc_base = vec3(.25, .248, .235) * (is_yard ? .92 : 1.0);
    s.c = mix(vec3(lum * .95, lum * .94, lum * .89), conc_base, is_yard ? .65 : .35) * slab_tone * (.88 + .20 * grit);

    // 4 x 4 m dark tarred expansion joints (~3.8 cm wide with irregular tar bleed).
    float edge = min(min(f.x, 1. - f.x), min(f.y, 1. - f.y));
    float w_seam = max(.0095 + .0035 * noise(wp.xz * .045), length(fwidth(q)) * .75);
    float tar = 1. - smoothstep(w_seam * .40, w_seam * 1.45, edge);
    float bleed = (1. - smoothstep(w_seam, w_seam * 5.0, edge)) * (.38 + .48 * noise(wp.xz * .025));
    s.c = mix(s.c * (1. - .30 * bleed), vec3(.026, .027, .030), tar * .94);
    s.rough = mix(mix(.88, .75, grit), .22, tar);

    // Hairline cracks on ~26% of slabs.
    if (rnd(sh + 3u) < .26) {
        float cr = abs(f.x - .5 + .22 * sin(f.y * 6. + rnd(sh + 5u) * 6.)) + .04 * (noise(wp.xz * .06) - .5);
        float cl = (1. - smoothstep(.002, .009, cr)) * smoothstep(.04, .22, f.y) * smoothstep(.96, .78, f.y);
        s.c *= 1. - .52 * cl;
    }

    // Curved forklift/HGV tyre tracks & scrub arcs + straight straddle-carrier wheel tracks.
    float track_s = sin(xm.y * .95 + noise(xm * .08) * 1.8);
    float track_c = sin(length(fract(xm / 18.) - .5) * 26. + noise(xm * .18) * 2.2);
    float tyre = max(
        smoothstep(.76, .97, abs(track_s)) * smoothstep(.30, .75, noise(wp.xz * .0020 + 9.)),
        smoothstep(.82, .98, abs(track_c)) * smoothstep(.52, .85, noise(wp.xz * .0035 - 4.))
    );
    s.c *= 1. - .34 * tyre;
    s.rough = mix(s.rough, .58, tyre * .55);

    // Dark hydraulic oil & diesel stains around parking bays and apron edges.
    float oil_n = noise(wp.xz * .0048 + 17.) * .68 + noise(wp.xz * .019 - 5.) * .32;
    float oil = smoothstep(.70, .89, oil_n);
    s.c *= 1. - .46 * oil;
    s.rough = mix(s.rough, .26, oil * .68);

    // Painted loading/parking bays half gone (faded yellow & white stripes 12 cm wide, heavily worn).
    vec2 bay = fract(xm / vec2(4.0, 8.0));
    float bw = max(.018, length(fwidth(xm / 4.0)) * .85);
    float line_x = 1. - smoothstep(bw * .5, bw * 1.5, min(bay.x, 1. - bay.x));
    float line_y = (1. - smoothstep(bw * .25, bw * .85, min(bay.y, 1. - bay.y))) * step(.04, bay.x) * step(bay.x, .96);
    float bay_zone = smoothstep(.28, .58, noise(xm * .042 + 3.7));
    float paint_wear = smoothstep(.30, .72, noise(wp.xz * .018 + 11.2) * .65 + noise(wp.xz * .075) * .35);
    float bay_line = max(line_x * step(.12, bay.y) * step(bay.y, .88), line_y) * bay_zone * paint_wear * (1. - tar);
    if (bay_line > .01) {
        vec3 bay_c = (wp.z > 362. * S) ? vec3(.62, .50, .16) : vec3(.64, .62, .56);
        s.c = mix(s.c, bay_c, bay_line * .72);
        s.rough = mix(s.rough, .72, bay_line * .4);
    }

    // Shallow residual port puddles in slab hollows.
    float dip = noise(wp.xz * .0016 + 31.) * .65 + noise(wp.xz * .0065) * .35;
    float pud = smoothstep(.74, .84, dip) * (1. - tar) * smoothstep(32000., 5000., length(rel));
    if (pud > .02) {
        s.c *= 1. - .40 * pud;
        s.rough = mix(s.rough, .04, pud);
        s.n = normalize(mix(s.n, flat_n, pud * .92));
        vec3 rr = reflect(normalize(rel), flat_n);
        s.emit += heavens(vec3(rr.x, abs(rr.y), rr.z)) * .22 * pud * (1. - .72 * F.hour.x);
    }
}

// ------------------------------------------------------------------------------------------------- Ship hull, superstructure, cranes & straddles
)GLSL" R"GLSL(
void big2_port_steel(vec3 wp, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind != 1u && v_kind != 4u) return;
    float h_m = (wp.y + 2560.) / 434.;
    bool in_docks = wp.x > 350. * S && wp.z > 245. * S && wp.z < 425. * S;
    if (!in_docks && m != 60u) return;

    // Yellow straddle carriers (mat 53 gloss yellow in docks, static prop v_kind == 1u, y < 13 m)
    if (m == 53u) {
        if (v_kind != 1u) return;
        bool is_yellow = s.c.r > .45 && s.c.g > .28 && s.c.b < .16 && wp.y > 0. && wp.y < 6000. && wp.z > 330. * S && wp.z < 405. * S;
        if (!is_yellow) return;
        float n1 = noise(v_tex.xy * .0022 + v_tex.zz * .0022);
        float n2 = noise(v_tex.xy * .011 + v_tex.zz * .011 + 5.1);
        // Chalked dusty yellow upper sides, oil/mud grime lower down, bolt rust runs
        float up_chalk = (.16 + .28 * max(0., flat_n.y)) * (.7 + .3 * n1);
        s.c = mix(s.c * vec3(.90, .86, .78), vec3(.58, .54, .38), up_chalk);
        float along = abs(flat_n.z) > abs(flat_n.x) ? v_tex.x : v_tex.z;
        float seam = 1. - smoothstep(.0, .035, min(fract(along / 850.), 1. - fract(along / 850.)));
        float rust_run = smoothstep(.52, .84, noise(vec2(along * .004, v_tex.y * .0015)) + .25 * n2) * (1. - abs(flat_n.y));
        float lower_grease = (1. - smoothstep(200., 1150., v_tex.y)) * smoothstep(.35, .78, n2);
        s.c *= 1. - .22 * seam;
        s.c = mix(s.c, vec3(.19, .065, .022), rust_run * .62);
        s.c = mix(s.c, vec3(.03, .028, .025), lower_grease * .72);
        s.rough = clamp(mix(.62, .88, up_chalk + rust_run * .4) - lower_grease * .35, .24, .92);
        return;
    }

    if (m != 60u) return;

    // Container ship (Meridian Tern) is drawn in the bobbing SHIP pass (v_kind == 4u); cranes are static props (v_kind == 1u)!
    bool ship_zone = (v_kind == 4u) && wp.x > 360. * S && wp.z > 280. * S && wp.z < 360. * S;
    bool ship_hull = ship_zone && wp.y < 6400.;
    bool ship_super = ship_zone && wp.y >= 6400. && wp.y < 16500. && dot(s.c, vec3(.33)) > .32;

    float n1 = noise(v_tex.xy * .0016 + v_tex.zz * .0016);
    float n2 = noise(v_tex.xy * .0075 + v_tex.zz * .0075 + 7.3);
    float n3 = noise(v_tex.xy * .032 + v_tex.zz * .032);
    float along = abs(flat_n.z) > abs(flat_n.x) ? v_tex.x : v_tex.z;

    if (ship_hull) {
        // 2 x 6 m welded & slightly dished hull plates (2604 u long x 868 u high)
        vec2 plate_uv = vec2(fract(along / 2604.), fract((v_tex.y + 4000.) / 868.));
        vec2 p_id = vec2(floor(along / 2604.), floor((v_tex.y + 4000.) / 868.));
        float p_tone = .91 + .18 * noise(p_id * 3.7 + 1.3);
        // Concave plate dish normal perturbation between welded frames (damps layer 37 vertical streak normals!)
        vec2 dish = (plate_uv - .5) * 2.0;
        vec3 t_along = abs(flat_n.z) > abs(flat_n.x) ? vec3(1., 0., 0.) : vec3(0., 0., 1.);
        s.n = normalize(mix(to_local(flat_n), s.n, .22) + t_along * (dish.x * .11) + vec3(0., dish.y * .095, 0.));
        float weld_x = 1. - smoothstep(.0, .016, min(plate_uv.x, 1. - plate_uv.x));
        float weld_y = 1. - smoothstep(.0, .026, min(plate_uv.y, 1. - plate_uv.y));
        float weld = min(1., weld_x + weld_y);
        s.ao = mix(v_ao, s.ao, .28) * (1. - .20 * weld);

        // Replace baked beige streaks of layer 37 on hull topsides with clean weathered navy steel so dished 2x6m plates & real scupper tears dominate!
        bool is_blue_hull = h_m > 1.92 && h_m < 14.5 && abs(flat_n.y) < .55;
        if (is_blue_hull) {
            vec3 clean_hull = vec3(.046, .096, .142) * (.88 + .22 * n1 + .08 * (n3 - .5));
            s.c = mix(s.c, clean_hull, .78);
        }
        s.c *= p_tone * (1. - .24 * weld);
        s.rough = clamp(mix(.46, .72, .42 + .32 * n1) + .14 * weld, .34, .92);

        // Subtle salt-chalked haze near lower hull spray zone
        float lum = dot(s.c, vec3(.299, .587, .114));
        float chalk = (.08 + .14 * n1) * (1. + .55 * (1. - smoothstep(1.2, 3.8, h_m)));
        s.c = mix(s.c, vec3(lum * .86 + .042, lum * .89 + .048, lum * .92 + .055), clamp(chalk, 0., .32));

        // Crisp orange-brown rust tears weeping specifically down from deck scupper ports (every 12 m) & bow hawsepipe!
        float scup_x = abs(fract(along / (12.0 * 434.) + .5) - .5);
        float scup_id = floor(along / (12.0 * 434.) + .5);
        float scup_len = 4.6 + 3.6 * noise(vec2(scup_id * 3.1, 1.7));
        float scup_drop = max(0., 10.95 - h_m);
        float scup_w = .014 + .024 * smoothstep(.0, scup_len, scup_drop) + .012 * n2;
        float scup_tear = (1. - smoothstep(scup_w * .35, scup_w * 1.45, scup_x)) * smoothstep(scup_len, .15, scup_drop) * step(h_m, 11.05);
        // Dramatic anchor hawsepipe rust & chain abrasion tear right under the bow anchor (v_tex.x ~ 31000..32600 u)
        float hawse_dx = abs(v_tex.x - 31820.) / 1250.;
        float hawse_drop = max(0., 9.55 - h_m);
        float hawse_w = .65 + .95 * smoothstep(.0, 7.5, hawse_drop);
        float hawse_fan = exp(-pow(hawse_dx / hawse_w, 2.0) * 1.55) * smoothstep(1.0, 8.9, h_m) * (1. - smoothstep(9.2, 10.4, h_m)) * (.72 + .28 * n2);
        // Subtle fine weld-seam rust ticks
        float weld_rust = weld * smoothstep(.62, .86, n2 * .6 + n3 * .4) * .45;
        float rust = clamp(max(scup_tear * (.90 + .10 * n2), max(hawse_fan * 1.60, weld_rust)), 0., .96) * (1. - abs(flat_n.y));
        vec3 rust_c = vec3(.34, .105, .026) * (.72 + .46 * n3);
        s.c = mix(s.c, rust_c, rust * .94);
        s.rough = mix(s.rough, .92, rust);

        // Wet mossy green-brown marine weed & algae waterline skirt right along the water surface (h_m = 0..1.05 m!)
        float weed_top = 1.02 + .22 * n1 + .12 * (n2 - .5);
        float weed = (1. - smoothstep(weed_top - .32, weed_top + .14, h_m)) * smoothstep(-.3, .08, h_m);
        if (weed > .01) {
            vec3 weed_c = mix(vec3(.048, .155, .034), vec3(.095, .130, .026), n2) * (.72 + .42 * n3);
            s.c = mix(s.c, weed_c, weed * .94);
            s.rough = mix(s.rough, .20 + .16 * n3, weed * .88);
        }
        // White salt spray crust right above weed band (1.4..2.7 m)
        float salt = smoothstep(1.42, 1.80, h_m) * (1. - smoothstep(2.15, 3.05, h_m)) * smoothstep(.42, .80, n2);
        s.c = mix(s.c, vec3(.52, .54, .53), salt * .36);
        return;
    }

    if (ship_super) {
        // White accommodation superstructure: subtle soot & rainwater streaks below decks and window corners
        float st_col = smoothstep(.42, .84, noise(vec2(along * .0045, floor(v_tex.y / 1215.) * 1.7)));
        float dy = fract(-(v_tex.y - 4860.) / 1215.);
        float streak = st_col * (1. - smoothstep(.05, .72, dy)) * (1. - abs(flat_n.y)) * (.55 + .45 * n2);
        s.c = mix(s.c, s.c * vec3(.62, .58, .54), streak * .58);
        s.c = mix(s.c, vec3(.22, .10, .04), streak * smoothstep(.64, .88, n2) * .35);
        s.rough = clamp(.56 + .24 * n1 + .15 * streak, .42, .90);
        return;
    }

    // Cranes (gantry, gantry_idle, luffing): faded sea blue with chalked upper sides,
)GLSL" R"GLSL(
    // welded plate joints & bolt rows, sharp vertical rust runs, black grease at sheaves & bogies!
    // Lift faded harbour sea-blue cleanly so shaded legs read steel-blue rather than near-black
    bool blue_crane = s.c.b > s.c.r * 1.05 && dot(s.c, vec3(.33)) < .26;
    if (blue_crane) s.c = mix(s.c, vec3(.095, .165, .235), .45);
    float lum = dot(s.c, vec3(.299, .587, .114));
    float up_chalk = (.18 + .38 * max(0., flat_n.y) + .12 * n1);
    s.c = mix(s.c, vec3(lum * .82 + .105, lum * .88 + .115, lum * .95 + .125), clamp(up_chalk, 0., .58));
    s.rough = clamp(mix(s.rough, .74, .48 + .26 * n1), .40, .92);

    // Plate girder splice seams & twin bolt rows every ~2.4 m along girders / legs
    float px = fract(along / 1040.);
    float py = fract(v_tex.y / 820.);
    float seam = min(1., (1. - smoothstep(.0, .020, min(px, 1. - px))) + (1. - smoothstep(.0, .024, min(py, 1. - py))));
    // Double bolt rows beside each plate splice
    float near_splice = step(min(px, 1. - px), .070) * step(.018, min(px, 1. - px));
    float bolt_y = fract(v_tex.y / 72.);
    float bolt = near_splice * (1. - smoothstep(.18, .36, abs(bolt_y - .5))) * smoothstep(28000., 4000., length(wp - F.cam.xyz));
    s.c *= 1. - .22 * seam - .30 * bolt;
    s.ao *= 1. - .18 * bolt;

    // Sharp vertical rust tears weeping down specifically from plate seams & bolt rows (never giant orange rectangles!)
    float near_seam_x = 1. - smoothstep(.0, .095 + .05 * n2, min(px, 1. - px));
    float drip_y = smoothstep(.05, .95, fract(-v_tex.y / 820.)) * smoothstep(.42, .80, n2 * .65 + n3 * .35);
    float rust = clamp((near_seam_x * drip_y * .85 + bolt * .52) * (1. - abs(flat_n.y)), 0., .78);
    s.c = mix(s.c, vec3(.19, .064, .020) * (.70 + .46 * n3), rust * .78);
    s.rough = mix(s.rough, .90, rust);

    // Black grease at sheaves, trolley track (y ~ 30-32 m = 13000..14000 u), and bogie trucks (y < 3 m)
    float bogie_g = 1. - smoothstep(200., 1350., v_tex.y);
    float sheave_g = 1. - smoothstep(0., 780., abs(v_tex.y - 13450.));
    float top_sheave = 1. - smoothstep(0., 950., abs(v_tex.y - 21600.));
    float grease = clamp(max(bogie_g, max(sheave_g * .88, top_sheave * .75)), 0., 1.) * smoothstep(.42, .80, n2 * .65 + n3 * .35);
    s.c = mix(s.c, vec3(.018, .017, .016), grease * .80);
    s.rough = mix(s.rough, .22, grease * .72);
}
)GLSL"

#define CITY_BIG2_CONTAINERS_AND_HERITAGE R"GLSL(
// ------------------------------------------------------------------------------------------------- Shipping containers (real 3D corrugation + crisp high-res stencil lettering)
void big2_container_weather(vec3 wp, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind != 1u && v_kind != 4u) return;
    // Skip crane machine houses high up on gantry booms (v_kind==1 && v_tex.y > 12500 u) & tiny gas-cage roofs
    bool is_house = (v_kind == 1u && v_tex.y > 12500.) || (v_kind == 1u && abs(flat_n.y) > .75 && max(abs(v_tex.x), abs(v_tex.z)) < 500.);
    if (is_house) return;
    // Per-container deterministic ID aligned to stack_a/b/c (x0 = -12.32 m = -5347 u, pitch = 6.16 m = 2673.4 u, H = 2.59 m = 1124.1 u)
    float x_rel = v_tex.x + 5347. + 106936.;
    float z_rel = v_tex.z + 3280. + 65600.;
    vec3 box_id = floor(vec3(x_rel / 2673.4, (v_tex.y + 40.) / 1124.1, z_rel / 1102.4));
    uint cid = hash(uint(int(box_id.x)) * 7919u ^ uint(int(box_id.y)) * 104729u ^ uint(int(box_id.z)) * 1299709u ^ v_seed);
    float r0 = rnd(cid), r1 = rnd(cid + 3u), r2 = rnd(cid + 7u), r3 = rnd(cid + 13u);

    // Reconstruct clean quiet marine painted steel directly from v_tint (bypassing the rusty tin roof photo in layer 82!)
    vec3 raw_col = rgb8(v_tint);
    if (dot(raw_col, vec3(1.)) > 2.85) {
        // Untinted single container: assign a quiet faded marine colour by v_seed
        int qi = int(hash(v_seed) % 5u);
        raw_col = qi == 0 ? vec3(.22, .055, .038)
                : qi == 1 ? vec3(.048, .105, .165)
                : qi == 2 ? vec3(.052, .120, .078)
                : qi == 3 ? vec3(.28, .20, .062)
                          : vec3(.22, .225, .21);
    }
    float along = abs(flat_n.z) > abs(flat_n.x) ? v_tex.x : v_tex.z;
    float y_in = fract((v_tex.y + 18.) / 1124.1);
    float n_r = noise(vec2(along * .0052 + r1 * 9., v_tex.y * .0068));
    float n_fine = noise(vec2(along * .026 + r0 * 5., v_tex.y * .032));
    float micro = .91 + .16 * n_fine + .08 * (n_r - .5);

    // Salt-chalked quiet marine paint: varied per container, lighter sun-chalk on roof & upper ribs
    float lum = dot(raw_col, vec3(.299, .587, .114));
    float fade = .12 + .20 * r0;
    s.c = mix(raw_col, vec3(lum * .90 + .040, lum * .90 + .040, lum * .88 + .038), fade) * (.86 + .28 * r1) * micro;
    s.c = mix(s.c, s.c * .78 + vec3(.065, .068, .070), max(0., flat_n.y) * .36);
    s.metal = .12;

    // Dents bending normals and scraping ribs
    float dent = noise(vec2(along * .0022 + r0 * 11., v_tex.y * .0028 + r1 * 7.)) - .5;
    float dent_hi = smoothstep(.22, .44, abs(dent));
    s.c *= 1. - .15 * dent_hi;
    s.n = normalize(s.n + vec3(dent * .32, dent * .20, dent * .16));
    s.rough = clamp(.56 + .24 * r2, .42, .90);

    // Realistic rust distribution: ~26% genuinely rusty boxes, ~74% clean faded marine paint with subtle rail/dent rust!
    float heavy_rust = step(.74, r3);
    float low_rail = 1. - smoothstep(.0, .14, y_in);
    float top_rail = smoothstep(.92, 1.0, y_in);
    float rust_src = n_r * .68 + n_fine * .32 + low_rail * .26 + top_rail * .10 + dent_hi * .24;
    float rust = smoothstep(.74 - .34 * heavy_rust, .94 - .24 * heavy_rust, rust_src);
    s.c = mix(s.c, vec3(.21, .072, .022) * (.72 + .46 * n_fine), rust * (.48 + .42 * heavy_rust));
    s.rough = mix(s.rough, .92, rust * .82);

    // Bold high-resolution shipping-line name & ISO code from big2_sheet Row 0 (distance-lod avoids mip collapse on 3D ribs!)
    float big2_l = size[12].w;
    bool long_side = abs(flat_n.y) < .35 && abs(v_n.z) > .45;
    if (long_side && big2_l > .5 && F.count.w != 0u) {
        float u_box = fract(x_rel / 2673.4);
        // For v_kind == 1u props, v_n is local; for v_kind == 4u (container_ship rotated ~189 deg), v_n is world-rotated!
        bool flip_u = (v_kind == 4u) ? (v_n.z > 0.) : (v_n.z < 0.);
        if (flip_u) u_box = 1. - u_box;
        if (u_box > .05 && u_box < .95 && y_in > .30 && y_in < .84) {
            uint line_id = cid % 8u;
            vec2 cell_o = vec2(float(line_id % 2u) * .5, float(line_id / 2u) * .0625);
            vec2 loc = vec2((u_box - .05) / .90, 1. - (y_in - .30) / .54);
            vec2 uv_s = cell_o + vec2(.006 + .488 * loc.x, .003 + .0565 * loc.y);
            float mip = clamp(log2(max(1., length(wp - F.cam.xyz) / 3400.)), 0., 2.8);
            vec4 lbl = textureLod(tColour, vec3(uv_s, big2_l), mip);
            float peel = smoothstep(.10, .54, n_fine * .55 + n_r * .45);
            float alpha = lbl.a * (.80 + .20 * peel) * (1. - rust * .58 * heavy_rust);
            // Dark paint uses crisp cream/white stencil; pale cream/grey containers use dark navy stencil!
            vec3 ink_col = lum > .22 ? vec3(.05, .08, .13) : lbl.rgb * (.94 + .12 * r1);
            s.c = mix(s.c, ink_col, clamp(alpha * 1.15, 0., .96));
            s.rough = mix(s.rough, .72, alpha * .45);
        }
    }
}

// ------------------------------------------------------------------------------------------------- Warehouses, Station & Market Hall: brick soot, ghost lettering, copper verdigris
)GLSL" R"GLSL(
void big2_heritage_weather(vec3 wp, vec3 flat_n, uint m, inout Surf s) {
    float h_m = wp.y / 434.;
    bool is_brick = (m >= 7u && m <= 10u) || m == 79u || m == 80u;
    bool is_stone = (m == 11u || m == 12u || m == 13u);

    // 1. Copper domes & lanterns (m == 28): standing-seam shading & richer teal-verdigris variation
    if (m == 28u && v_kind == 1u) {
        float ang = atan(v_tex.z, v_tex.x);
        float seam_f = abs(fract(ang * (24. / 6.28318)) - .5);
        float rib_ao = smoothstep(.0, .09, seam_f);
        float pat_n = noise(vec2(ang * 4.5, h_m * 1.4)) * .6 + noise(vec2(ang * 13., h_m * 4.5)) * .4;
        vec3 verd = mix(vec3(.14, .34, .27), vec3(.24, .48, .38), pat_n);
        vec3 dark_c = vec3(.08, .15, .12);
        s.c = mix(s.c, mix(dark_c, verd, .38 + .62 * rib_ao), .72);
        // Dark rainwater streaks down from lantern base
        float run = smoothstep(.42, .80, noise(vec2(ang * 9. + 2.1, h_m * .6))) * smoothstep(2.5, .2, fract(h_m * .25));
        s.c *= 1. - .22 * run;
        s.rough = clamp(.52 + .26 * pat_n, .38, .86);
        return;
    }

    // 2. Green verdigris runoff streaks on sandstone/limestone BELOW copper domes (Market Hall & Station clock tower!)
    if (is_stone && v_kind == 1u && abs(flat_n.y) < .65) {
        bool near_market = wp.x > 210. * S && wp.x < 245. * S && wp.z > 245. * S && wp.z < 306. * S && h_m > 10.2 && h_m < 17.5;
        bool near_station = wp.x > 235. * S && wp.x < 285. * S && wp.z > 395. * S && wp.z < 445. * S && h_m > 22.0 && h_m < 47.0;
        if (near_market || near_station) {
            float along = (abs(flat_n.x) > abs(flat_n.z) ? wp.z : wp.x) / 434.;
            float top_ref = near_market ? 16.5 : 46.5;
            float below = max(0., top_ref - h_m);
            float n1 = noise(vec2(along * 2.2, h_m * .25));
            float n2 = noise(vec2(along * 7.5 + 4.1, h_m * .85));
            float col_s = smoothstep(.20, .66, n1 * .55 + n2 * .45);
            float streak = col_s * (1. - smoothstep(.1, 5.0 + 2.4 * n1, below));
            vec3 verd_stain = vec3(.11, .42, .30) * (.76 + .34 * n2);
            s.c = mix(s.c, verd_stain, clamp(streak * .88, 0., .88));
            s.rough = mix(s.rough, .88, streak * .45);
        }
        // Subtle coal soot under sandstone cornices & arch heads on Market Hall & Station
        if (wp.x > 210. * S && wp.x < 285. * S && ((wp.z > 245. * S && wp.z < 306. * S) || (wp.z > 395. * S && wp.z < 445. * S))) {
            float under = smoothstep(.10, -.45, flat_n.y);
            float sn = noise(wp.xz * .0045 + wp.yy * .003);
            s.c *= 1. - (.30 * under + .10 * sn * smoothstep(2.0, 14.0, h_m));
        }
        return;
    }

    // 2b. Clean vertical rainwater streaks under office tower spandrel sills (m == 19 alu on facades)
    if (m == 19u && (v_kind == 2u || v_kind == 3u) && abs(flat_n.y) < .45) {
        float along = (abs(flat_n.x) > abs(flat_n.z) ? wp.z : wp.x) / 434.;
        float fy = fract((h_m - 1.8) / 3.54);
        float below_sill = smoothstep(.36, .26, fy) * smoothstep(.02, .26, fy);
        float sn = noise(vec2(along * 5.2, h_m * .4)) * .6 + noise(vec2(along * 14.0, h_m * 1.2)) * .4;
        float streak = below_sill * smoothstep(.38, .78, sn);
        // Sleek dark blue-grey anodised tone with subtle rainwater drip marks under sills
        s.c = mix(s.c, s.c * vec3(.62, .65, .68), streak * .42);
        return;
    }

    // 3. English-bond brick soot under sills/copings & painted old firm lettering on brick warehouses
    if (is_brick && abs(flat_n.y) < .45) {
        bool docks_ware = wp.x > 355. * S && wp.z > 335. * S && wp.z < 465. * S;
        bool civic_brick = (wp.x > 210. * S && wp.x < 285. * S && ((wp.z > 245. * S && wp.z < 306. * S) || (wp.z > 395. * S && wp.z < 445. * S)));
        if (docks_ware || civic_brick) {
            float along = (abs(flat_n.x) > abs(flat_n.z) ? wp.z : wp.x) / 434.;
            // Subtle English-bond header/stretcher course rhythm (7.5 cm course height, 22.5 cm / 11.2 cm alternating)
            float course = floor(h_m / .075);
            float is_head = mod(course, 2.0);
            float b_len = mix(.225, .1125, is_head);
            float b_id = floor(along / b_len + is_head * .5);
            float b_var = noise(vec2(b_id * 1.73, course * 2.31));
            s.c *= .92 + .16 * b_var;

            // Soot under copings and under window sills (keep Station/Market brick rich red, soot localized!)
            float flr_y = fract((h_m - .3) / 3.54);
            float under_sill = smoothstep(.16, .0, abs(flr_y - .26)) * smoothstep(.26, .08, flr_y);
            float coping_soot = docks_ware ? smoothstep(12.2, 14.9, h_m) : (smoothstep(10.8, 12.2, h_m) * (1. - smoothstep(12.6, 13.8, h_m)) + smoothstep(15.6, 17.2, h_m)) * .55;
            float n_soot = noise(vec2(along * .85, h_m * .55)) * .6 + noise(vec2(along * 3.4, h_m * 1.8)) * .4;
            float soot = clamp(coping_soot * (.32 + .46 * n_soot) + under_sill * (.28 + .38 * n_soot), 0., .58);
            s.c = mix(s.c, s.c * vec3(.44, .42, .40), soot);
            s.rough = clamp(s.rough + soot * .08, .4, 1.);
        }

        // Painted old firm lettering directly on the uninterrupted 1.25 m brick spandrel frieze bands between storeys!
        float big2_l = size[12].w;
        if (docks_ware && (v_kind == 2u || v_kind == 3u) && big2_l > .5 && F.count.w != 0u) {
            bool w_12 = wp.x > 425. * S && wp.x < 439. * S && wp.z > 389. * S && wp.z < 403. * S;
            bool w_14 = wp.x > 373. * S && wp.x < 385. * S && wp.z > 402. * S && wp.z < 414. * S;
            // Exact clean brick bands between arched window tops & sills above (extra 6 cm clearance over arch keystone!)
            float y_base = w_12 ? 4.06 : 3.86;
            bool band_mid = h_m > y_base + 3.00 && h_m < y_base + 4.24;
            bool band_top = h_m > y_base + 6.54 && h_m < y_base + 7.78;
            if ((w_12 || w_14) && (band_mid || band_top)) {
                vec2 tang = normalize(vec2(-flat_n.z, flat_n.x));
                vec2 center = w_12 ? vec2(432.0 * S, 395.8 * S) : vec2(379.1 * S, 407.4 * S);
                float u_m = dot(wp.xz - center, tang) / 434.;
                float v_m = band_mid ? (h_m - (y_base + 3.00)) / 1.24 : (h_m - (y_base + 6.54)) / 1.24;
                float u_n = u_m / 15.6 + .5;
                if (u_n > .02 && u_n < .98 && v_m > .02 && v_m < .98) {
                    int sign_i = w_12 ? (band_top ? 0 : 1) : (band_mid ? 2 : 3);
                    vec2 cell_o = vec2(float(sign_i % 2) * .5, .25 + float(sign_i / 2) * .125);
                    vec2 uv_w = cell_o + vec2(.006 + .488 * u_n, .005 + .115 * (1. - v_m));
                    float mip_w = clamp(log2(max(1., length(wp - F.cam.xyz) / 4500.)), 0., 2.5);
                    vec4 txt = textureLod(tColour, vec3(uv_w, big2_l), mip_w);
                    float flake = smoothstep(.18, .66, noise(wp.xz * .022 + wp.yy * .025) * .6 + noise(wp.xz * .085) * .4);
                    vec3 ghost_c = mix(txt.rgb * .92, s.c * (.38 + txt.rgb * 1.55), .22);
                    s.c = mix(s.c, ghost_c, txt.a * (.68 + .30 * flake));
                    s.rough = mix(s.rough, .90, txt.a * .45);
                }
            }
        }
    }
}

void big2_surface(vec3 wp, vec3 rel, vec3 flat_n, uint m, inout Surf s) {
    if (v_kind == 0u) {
        big2_port_apron(wp, rel, flat_n, m, s);
    } else if (v_kind == 1u || v_kind == 4u) {
        if (m == 60u || m == 53u) big2_port_steel(wp, flat_n, m, s);
        else if (m == 20u) big2_container_weather(wp, flat_n, m, s);
        if (v_kind == 1u && (m == 28u || m == 11u || m == 12u || m == 13u || (m >= 7u && m <= 10u) || m == 79u || m == 80u))
            big2_heritage_weather(wp, flat_n, m, s);
    } else if (v_kind == 2u || v_kind == 3u) {
        big2_heritage_weather(wp, flat_n, m, s);
    }
}
)GLSL"
