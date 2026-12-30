// Daytime light and shadow: distance-dependent PCSS sun shadows, tight contact occlusion,
// sky/bounce tuning, coastal aerial perspective, and 1997 daylight exposure.
// Included by city_shaders.h (after sunlight_() so city_actor.h slicing stays intact).
R"GLSL(
layout(binding=85) uniform sampler2DArray tShadowRaw;

// Daytime weight: 1 on clear/partly cloudy day, 0 at night, attenuated at dusk/rain/snow
// so views 13 (dusk), 14 (night), 15 (wet), rain, snow and underground stay untouched.
float day_weight() {
    float dry_air = (1. - .65 * smoothstep(.05, .45, F.wet.x))
                  * (1. - .65 * smoothstep(.05, .45, max(F.wet.z, F.breeze.y)));
    return (1. - F.hour.x) * (1. - .82 * F.hour.y) * dry_air;
}

// The higher sight lines have a cooler veil of air. Leave it at its
// horizon colour at the limit so that land dissolves into the sky.
vec3 high_air(vec3 c,float left) {
    float a=smoothstep(3500.,26000.,F.cam.y)*day_weight()*(1.-grey())*
            (1.-F.disc.w)*(1.-F.bank.z)*(1.-smoothstep(.02,.45,F.year.y));
    vec3 ink=mix(vec3(.67,.79,1.),vec3(1.18,1.13,1.07),smoothstep(.04,.34,dot(c,vec3(.25,.65,.10))));
    vec3 blue=F.mist.rgb*vec3(.30,.48,.79);
    return mix(mix(F.mist.rgb,c,left),mix(blue,c*ink,left),a*smoothstep(.02,.64,left));
}

// Interleaved gradient noise in [0, 1): high-frequency blue-noise-like pattern, no crawling or banding.
float day_ign(vec2 px) {
    return fract(52.9829189 * fract(dot(px, vec2(.06711056, .00583715))));
}

// Compile-time constant Vogel disc tables (strictly constant loop bounds -> unrolled into immediates, zero lmem).
const vec2 DAY_V4[4] = vec2[4](
    vec2( .35355,  .00000), vec2(-.45212,  .41391),
    vec2( .06944, -.78757), vec2( .66270,  .65962)
);
const vec2 DAY_V8[8] = vec2[8](
    vec2( .25000,  .00000), vec2(-.31970,  .29268),
    vec2( .04910, -.55689), vec2( .46860,  .46642),
    vec2(-.73084, -.17134), vec2( .59219, -.57101),
    vec2(-.15731,  .88783), vec2(-.45716, -.85319)
);

// Fast unrolled 4-tap rotated Vogel PCF for Cascades 1 and 2 (and narrow Cascade 0->1 seam blend).
float day_pcf4(vec3 rel, vec3 n, int ci, mat2 rot, float inv_size) {
    float rad = F.casc[ci].w;
    if (rad <= 0.) return 1.;
    float texel = 2. * rad * inv_size;
    float ndl = clamp(dot(n, F.sun.xyz), 0., 1.);
    float off_n = ci == 2 ? 220. : texel * mix(1.35, .45, ndl);
    vec3 q = rel + n * off_n - F.casc[ci].xyz;
    vec2 u = vec2(dot(q, F.light[0].xyz), dot(q, F.light[1].xyz)) / rad;
    if (max(abs(u.x), abs(u.y)) > .97) return 1.;
    vec2 uv = u * .5 + .5;
    float z = -dot(q, F.light[2].xyz) / F.light[0].w * .5 + .5;
    float bias = (ci == 2 ? 22. : 6.0) / F.light[0].w;
    float r_uv = (ci == 2 ? 1.65 : 2.35) * inv_size;
    float low = F.disc.w*smoothstep(.55,.95,n.y);
    vec2 slope = vec2(dot(n,F.light[0].xyz),dot(n,F.light[1].xyz))*low*rad/(max(ndl,.025)*F.light[0].w);
    float sum = 0.;
    for (int k = 0; k < 4; ++k)
        sum += texture(tShadow, vec4(uv + (rot * DAY_V4[k]) * r_uv, float(ci), z - bias + dot((rot * DAY_V4[k]) * r_uv, slope)));
    return sum * .25;
}

// Distance-dependent PCSS on Cascade 0 (0..22 m: full foreground contact, soft distance-growing edges & dappled leaves),
// transitioning cleanly into fast unrolled 4-tap rotated Vogel PCF on Cascades 1 and 2.
// Also outputs zero-extra-fetch Cascade 0 micro-contact ambient multiplier (micro_ao).
float day_sunlight_ex(vec3 rel, vec3 n, float open_, out float micro_ao) {
    micro_ao = 1.;
#if defined(FOLK_LIGHT) || defined(WINDOWS) || defined(LEAVES)
    return sunlight_(rel, n);
#else
    float inv_size = 1. / float(textureSize(tShadow, 0).x);
    float ang = 6.2831853 * day_ign(gl_FragCoord.xy);
    float ca = cos(ang), sa = sin(ang);
    mat2 rot0 = mat2(ca, sa, -sa, ca);

    float rad0 = F.casc[0].w;
    if (rad0 > 0.) {
        float ndl = max(dot(n, F.sun.xyz), 0.);
        float texel = 2. * rad0 * inv_size;
        vec3 q = rel + n * (texel * mix(1.35, .42, clamp(ndl, 0., 1.))) - F.casc[0].xyz;
        vec2 u = vec2(dot(q, F.light[0].xyz), dot(q, F.light[1].xyz)) / rad0;
        float m = max(abs(u.x), abs(u.y));
        if (m <= .97) {
            float edge_fade = 1. - smoothstep(.86, .97, m);
            vec2 uv = u * .5 + .5;
            float depth_span = 2. * F.light[0].w;
            float z_rec = -dot(q, F.light[2].xyz) / F.light[0].w * .5 + .5;

            // Analytic receiver-plane slope in shadow UV space (tight contact, zero acne).
            // At grazing incidence the depth of the street itself changes very
            // quickly across a texel. Compare on its plane even for the outer taps.
            float grazing = F.disc.w*smoothstep(.55,.95,n.y);
            float nx = dot(n, F.light[0].xyz), ny = dot(n, F.light[1].xyz), nz = max(ndl, mix(.25,.025,grazing));
            vec2 dz_duv = vec2(nx, ny) * (rad0 / (nz * F.light[0].w));
            float dz_len = length(dz_duv);
            float dz_max = mix(1.6,40.,grazing) * rad0 / F.light[0].w;
            if (dz_len > dz_max) dz_duv *= dz_max / dz_len;

            float base_bias = 1.6 / F.light[0].w;
            float sh = 1.;
            float contact_m = 10., near_occ = 0.;

            if (F.wet.w < 1.5) {
                float r_uv = 1.8 * inv_size;
                float sum = 0.;
                for (int k = 0; k < 4; ++k) {
                    vec2 off = (rot0 * DAY_V4[k]) * r_uv;
                    sum += texture(tShadow, vec4(uv + off, 0., z_rec + dot(off, dz_duv) - base_bias));
                }
                sh = sum * .25;
            } else {
                // 1. Unrolled 5-tap raw-depth blocker search (exact center uv + 4 Vogel disc taps).
                float search_uv = 76. / (2. * rad0);
                float blocker_sum = 0., z_min = 1., z_max = 0.;
                int blockers = 0;

                float zb0 = textureLod(tShadowRaw, vec3(uv, 0.), 0.).r;
                if (zb0 < z_rec - base_bias) {
                    blocker_sum = zb0; z_min = zb0; z_max = zb0; blockers = 1;
                }
                for (int k = 0; k < 4; ++k) {
                    vec2 off = (rot0 * DAY_V4[k]) * search_uv;
                    float zb = textureLod(tShadowRaw, vec3(uv + off, 0.), 0.).r;
                    if (zb < z_rec + dot(off, dz_duv) - base_bias) {
                        blocker_sum += zb;
                        z_min = min(z_min, zb);
                        z_max = max(z_max, zb);
                        ++blockers;
                    }
                }

                if (blockers > 0) {
                    float d_m = max(0., (z_rec - blocker_sum / float(blockers)) * (depth_span / 434.));
                    contact_m = max(0., (z_rec - z_max) * (depth_span / 434.));
                    if (blockers == 5 && d_m > .08 && d_m < 3.2 && (z_max - z_min) * depth_span < 260.)
                        near_occ = (1. - smoothstep(.55, 3.1, d_m)) * smoothstep(.06, .18, d_m);

                    // Distance-growing penumbra radius (metres):
                    //   0 m contact -> ~1.1 cm edge | 2 m throw -> ~5 cm edge | 20 m roof -> ~34 cm soft edge (the sun is half a degree wide)
                    float pen_m = .0055 + d_m * .0105 / (1. + d_m * .012);
                    float pen_uv = max(min(pen_m * 434., 90.) / (2. * rad0), .45 * inv_size);

                    if (blockers == 5 && (z_max - z_min) * depth_span < 150. && pen_uv < search_uv * .65) {
                        sh = 0.;
                    } else {
                        // 2. Unrolled 8-tap circular Vogel-disc PCF (rotated 90 deg from blocker search).
                        mat2 rot1 = mat2(-sa, ca, -ca, -sa);
                        float sum = 0.;
                        for (int k = 0; k < 8; ++k) {
                            vec2 off = (rot1 * DAY_V8[k]) * pen_uv;
                            sum += texture(tShadow, vec4(uv + off, 0., z_rec + dot(off, dz_duv) - base_bias));
                        }
                        sh = sum * .125;
                    }
                }
            }

            if (edge_fade < .995) sh = mix(day_pcf4(rel, n, 1, rot0, inv_size), sh, edge_fade);

            if (contact_m < .11 || near_occ > .005) {
                float dw = day_weight();
                float sh_inv = 1. - sh;
                if (contact_m > .003 && contact_m < .11 && ndl > .14)
                    micro_ao *= 1. - .42 * (1. - smoothstep(.012, .095, contact_m)) * sh_inv * smoothstep(.14, .34, ndl) * dw;
                if (near_occ > .005 && n.y > .45)
                    micro_ao *= 1. - .34 * near_occ * sh_inv * mix(.65, 1., smoothstep(.85, .42, open_)) * dw;
            }
            return sh;
        }
    }

    // Cascades 1 and 2: fast unrolled 4-tap rotated Vogel PCF.
    float rad1 = F.casc[1].w;
    if (rad1 > 0.) {
        vec3 q1 = rel - F.casc[1].xyz;
        if (max(abs(dot(q1, F.light[0].xyz)), abs(dot(q1, F.light[1].xyz))) <= rad1 * .96)
            return day_pcf4(rel, n, 1, rot0, inv_size);
    }
    return day_pcf4(rel, n, 2, rot0, inv_size);
#endif
}

float day_sunlight(vec3 rel, vec3 n) {
    float dummy_ao;
    return day_sunlight_ex(rel, n, 1., dummy_ao);
}

float plan_at(vec2 xz);
// Step 2 (static geometry contact): kerb/gutter corners, prop bases, and recessed doorway/window reveals.
// Called in mesh_fs outside WINDOWS/LEAVES so glass & foliage shaders pay zero register cost.
// Balanced against rock.cpp half-res SSAO (uAo.x=220, strength 0.75).
void day_geom_contact(vec3 p, vec3 rel, vec3 flat_n, inout Surf s) {
#if !defined(FOLK_LIGHT) && !defined(WINDOWS) && !defined(LEAVES)
    float d2 = dot(rel, rel);
    if (d2 > 36000. * 36000. || F.field.w <= 0. || abroad(p)) return;
    float dw = day_weight();
    if (dw <= .005) return;
    float w = dw * (1. - smoothstep(18000. * 18000., 36000. * 36000., d2));

    if (v_kind == 0u) {
        if (v_mat == 34u && abs(flat_n.y) < .55) {
            float k = smoothstep(.84, .52, v_ao);
            float k2 = smoothstep(.74, .50, v_ao);
            s.ao *= 1. - .36 * (k * k) * w;
            s.c *= 1. - .22 * (k2 * k2) * w;
        } else if (flat_n.y > .65 && v_ao < .76 &&
                   (v_mat == 29u || v_mat == 30u || v_mat == 31u || v_mat == 32u || v_mat == 33u || v_mat == 52u)) {
            float g = smoothstep(.76, .45, v_ao);
            float g2 = smoothstep(.66, .44, v_ao);
            s.ao *= 1. - .36 * (g * g) * w;
            s.c *= 1. - .22 * (g2 * g2) * w;
        }
    } else if (v_kind == 2u && v_tex.z < -12.) {
        float rev = smoothstep(-12., -92., v_tex.z);
        float door = smoothstep(-92., -280., v_tex.z);
        float head = flat_n.y < -.45 ? .14 : 0.;
        s.ao *= (1. - (.26 + head) * rev * w) * (1. - .22 * door * w);
    } else if (v_kind == 1u && v_tex.y >= -4. && v_tex.y < 380.) {
        float above_g = p.y - plan_at(p.xz + flat_n.xz * 650.);
        if (above_g > -40. && above_g < 420.) {
            if (v_tex.y < 38. && flat_n.y < .78) {
                float pf = (1. - smoothstep(3., 34., v_tex.y)) * smoothstep(-4., 1., v_tex.y);
                s.ao *= 1. - .40 * pf * w;
                s.c *= 1. - .26 * (1. - smoothstep(2., 18., v_tex.y)) * smoothstep(-4., 1., v_tex.y) * w;
            }
            float low_cav = (1. - smoothstep(140., 360., v_tex.y)) * smoothstep(.78, .44, v_ao);
            s.ao *= 1. - .24 * low_cav * w;
        }
    }
#endif
}

// Step 4: Thin daytime coastal aerial perspective lifting dark far houses & roofs (200 m on, soft onset from 80 m),
// stronger toward the sun and by the sea/harbour, clearer after rain. Weather/hour (F.fog, F.hour, F.bank) intact.
vec3 day_haze(vec3 c, vec3 rel, float d, float way) {                     // way: as long as it would be over the sea (air_way)
#ifdef FOLK_LIGHT
    return c;
#else
    // (No returns, and straight ramps: every program has this, and the largest is close to what the card takes.)
    float dw = day_weight() * (1. - .85 * F.bank.z) * (1. - .65 * clamp(F.year.y * 2.222 - .111, 0., 1.));
    float d_m = d * (1. / 434.);
    float onset = smoothstep(78., 225., d_m);
    float after_rain = 1. - .62 * clamp(F.wet.y, 0., 1.);
    float sun_cos = max(dot(rel, F.sun.xyz) / d, 0.);
    float mie = (sun_cos * sun_cos * sun_cos) * F.sun.w * (1. - .8 * grey());

    vec2 mid_uv = (F.cam.xz + rel.xz * .6) * (1. / 1024.);
    float sea_f = clamp(max((295. - mid_uv.y) * (1. / 155.), (mid_uv.x - 300.) * (1. / 130.)), 0., 1.)
                * (1. - .55 * clamp((F.cam.y + rel.y * .6 - 1200.) * (1. / 7300.), 0., 1.));

    // The smoke of the town: over the hill (from block 512 on) there is only the air itself, as over the country behind it.
    float tau = max(0., way * (1. / 434.) - 75.) * (1. / 1020.) * onset * dw * after_rain * (1. + .50 * mie + .45 * sea_f) * clamp(14. - mid_uv.y * .025, 0., 1.);
    float h = min(1. - exp2(-tau * 1.442695), .62);

    // The mist's colour is the horizon's. What stands above it has a deeper sky behind it, and air of that colour before it:
    // in the horizon's a far tower was paler than the sky and looked like glass.
    float up = max(rel.y, 0.), above = up / (up + .03 * d) * (1. - grey());
    vec3 haze_col = mix(F.mist.rgb * (vec3(.93, .95, .98) - vec3(.49, .40, .16) * above), vec3(.78, .77, .74), .40 * mie);
    float lum = dot(c, vec3(.2126, .7152, .0722));
    float dark_lift = h * (.12 + .20 * onset) * clamp((.11 - lum) * 10.2, 0., 1.);
    // A clear view down from a roof is mostly above the street haze.
    // The shared air law already accounts for extinction there. Preserve
    // the contrast of the roofs and let the shaded slopes take sky light.
    float high = smoothstep(3500.,26500.,max(F.cam.y,F.cam.y+rel.y));
    float clear = high * dw * (1.-grey()) * (1.-F.disc.w) * onset;
    haze_col *= mix(vec3(1.),vec3(.38,.59,.98),clear);
    h *= 1.-.68*clear;
    dark_lift *= 1.-.90*clear;
    return mix(c, haze_col, min(h + dark_lift * (1. - h), .70 - .15 * above));
#endif
}
)GLSL"
