// Close-up people realism (0.8 m .. 8 m): even living matte skin with relief/gloss pores,
// natural eyes, strand hair (honey/ash/straw blond, red-free brown, blue-free grey) with narrow
// white-gold highlights, fwidth-filtered cloth weaves (zero moire), folds/seams/buttons/collars/mud.
// Included inside city_people_shaders.h (folk_fs). Pure ASCII, LF line endings.
R"GLSL(
float folk_sq(float x) { return x * x; }
float folk_tvis(float fw_cycles) {
    return smoothstep(1.5, 3.0, 1.0 / max(fw_cycles, 1e-4));
}
vec3 folk_bump(vec3 n, float h, float scale) {
    vec3 px = dFdx(v_rel), py = dFdy(v_rel);
    vec3 r1 = cross(py, n), r2 = cross(n, px);
    float det = dot(px, r1);
    if (abs(det) < 1e-10) return n;
    vec3 g = sign(det) * (dFdx(h) * r1 + dFdy(h) * r2) * scale;
    float gl = length(g), cap = abs(det) * 0.55;
    if (gl > cap) g *= cap / gl;
    return normalize(abs(det) * n - g);
}
float folk_ign(vec2 fc) {
    return fract(52.9829189 * fract(dot(fc, vec2(0.06711056, 0.00583715))));
}
// Exact normalized head coordinates: (0,0,0) = bridge between eyes, in man-equivalent metres.
void folk_head_frame(uint figure, out vec3 eye_mid, out float hscale, out float ex) {
    const vec3 MID[4] = vec3[4](
        vec3(0.0, 1.6861, 0.1049), vec3(0.0, 1.6126, 0.0383),
        vec3(0.0, 1.3312, 0.0836), vec3(0.0, 1.3258, 0.0339));
    const float SC[4] = float[4](1.0, 0.93, 0.78, 0.76);
    const float EX[4] = float[4](0.0332, 0.0309, 0.0254, 0.0247);
    uint f = figure & 3u;
    eye_mid = MID[f]; hscale = SC[f]; ex = EX[f];
}
// Age from bit[1].more (written by fit_s_folk2.py) with safe fallback by head layer.
float folk_age(uint own_, uint hlayer, uint figure) {
    uint m = look[own_].bit_[1].more;
    if ((m & 255u) != 0u) return float(m & 255u);
    if (figure >= 2u) return 11.0;
    if (hlayer == 2u || hlayer == 38u || hlayer == 39u) return 68.0;
    if (hlayer == 4u || hlayer == 11u || hlayer == 16u || hlayer == 17u || hlayer == 33u) return 52.0;
    return 34.0 + float(hash(own_ * 37u) % 24u);
}
uint folk_bald_kind(uint own_, uint hlayer) {
    uint m = look[own_].bit_[1].more;
    if ((m & 255u) != 0u) return (m >> 8) & 3u;
    if (hlayer == 15u) return 1u;
    if (hlayer == 2u || hlayer == 11u || hlayer == 16u || hlayer == 17u) return 2u;
    return 0u;
}
// Unpack runtime per-person variation (21 exact integer bits in w_fit.y).
uint folk_var() { return uint(max(0.0, floor(w_fit.y + 0.5))); }

// 1997 muted British coat hue variation when two nearby people share a look.
vec3 folk_coat_hue(vec3 c, uint coat_var, bool is_work) {
    if (coat_var == 0u || is_work) return c;
    const vec3 PAL[15] = vec3[15](
        vec3(0.095, 0.115, 0.072), vec3(0.042, 0.065, 0.112), vec3(0.165, 0.068, 0.048),
        vec3(0.245, 0.185, 0.105), vec3(0.135, 0.038, 0.052), vec3(0.038, 0.088, 0.064),
        vec3(0.075, 0.078, 0.086), vec3(0.052, 0.102, 0.112), vec3(0.115, 0.076, 0.048),
        vec3(0.112, 0.062, 0.098), vec3(0.220, 0.205, 0.170), vec3(0.072, 0.112, 0.175),
        vec3(0.225, 0.155, 0.055), vec3(0.074, 0.090, 0.054), vec3(0.145, 0.138, 0.128));
    vec3 target = PAL[(coat_var - 1u) % 15u];
    float lum_c = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float lum_t = max(dot(target, vec3(0.2126, 0.7152, 0.0722)), 0.025);
    float keep_lum = mix(lum_t, lum_c, 0.35);
    vec3 shifted = target * clamp(keep_lum / lum_t, 0.55, 1.55);
    return clamp(shifted, vec3(0.020), vec3(0.56));
}
// Realistic hair shade variation: red-free browns, honey/ash/straw blonds, warm-neutral greys.
vec3 folk_hair_hue(vec3 h, uint hair_var, float age_yrs) {
    if (hair_var == 0u) return h;
    float lum = dot(h, vec3(0.2126, 0.7152, 0.0722));
    if (lum < 0.022) {
        const vec3 DARKS[4] = vec3[4](
            vec3(0.016, 0.014, 0.012), vec3(0.026, 0.021, 0.017),
            vec3(0.022, 0.020, 0.018), vec3(0.036, 0.029, 0.022));
        return DARKS[(hair_var - 1u) & 3u];
    }
    if (age_yrs > 60.0) {
        const vec3 GREYS[4] = vec3[4](
            vec3(0.25, 0.235, 0.210), vec3(0.35, 0.330, 0.298),
            vec3(0.17, 0.158, 0.142), vec3(0.46, 0.435, 0.392));
        return GREYS[(hair_var - 1u) & 3u];
    }
    // Espresso, dark walnut, medium neutral brown, light ash brown, soft chestnut,
    // ash blond (#9C8460), honey blond (#B08D57), straw blond (#C9AE7C) pre-balanced for film shoulder.
    const vec3 HAIRS[8] = vec3[8](
        vec3(0.022, 0.018, 0.014), vec3(0.048, 0.034, 0.023), vec3(0.088, 0.062, 0.040),
        vec3(0.148, 0.108, 0.070), vec3(0.125, 0.082, 0.048), vec3(0.342, 0.218, 0.108),
        vec3(0.445, 0.239, 0.076), vec3(0.562, 0.360, 0.150));
    return HAIRS[(hair_var - 1u) & 7u];
}
)GLSL"
R"GLSL(
// ---- 1. SKIN: one even base tone per person, zero red clipping or colour noise, fine pores ONLY as
//         relief & micro-gloss, soft capillary warmth at nose/ears/cheeks/knuckles, blood-warm shade.
// Returns bump height & scale (caller invokes folk_bump in uniform control flow -> zero derivative seams).
void folk_skin_detail(inout vec3 c, inout float oil, inout float ao, out float thin_sss,
                      out float out_h, out float out_bs, vec3 bp, uint figure, uint own_, uint hlayer,
                      float far, bool is_head, float skin_a) {
    thin_sss = 0.0;
    out_h = 0.0;
    out_bs = 0.0;
    oil = 0.032;                                             // genuinely matte skin by default
    // Proportional base-tone lift only on darkest tones; NEVER per-channel upper clamp (preserves R:G:B hue!).
    c = max(c, vec3(0.022, 0.012, 0.008));
    vec2 sp = vec2(bp.x + bp.z * 0.55, bp.y - bp.z * 0.35);
    float sp_fw = max(fwidth(sp.x), fwidth(sp.y));
    float fine8 = 1.0 - smoothstep(5.0, 8.0, far);
    if (fine8 <= 0.001) return;
    float fine3 = 1.0 - smoothstep(1.2, 3.2, far);
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float age_yrs = folk_age(own_, hlayer, figure);
    float old45 = smoothstep(46.0, 66.0, age_yrs);
    float old60 = smoothstep(61.0, 76.0, age_yrs);
    uint var = folk_var();
    float pseed = float((own_ ^ (var >> 15)) & 127u) * 1.73;

    // Fine dermal pores ONLY as relief and micro-gloss (NEVER as colour; fwidth-gated for zero shimmer).
    float pore_vis = folk_tvis(sp_fw * 265.0) * fine3;
    float pore1 = pore_vis > 0.005 ? (noise(sp * 1050.0 + pseed) - 0.5) * pore_vis : 0.0;
    float pore_w = 1.0;

    if (is_head) {
        vec3 eye_mid; float hscale, ex;
        folk_head_frame(figure, eye_mid, hscale, ex);
        vec3 hp = (bp - eye_mid) / hscale;
        float ax = abs(hp.x);
        float blush_k = mix(0.45, 1.0, smoothstep(0.05, 0.28, lum)) * fine8;

        // Soft, wide capillary warmth slightly redder only at cheeks, nose, and ears (rosy, never orange/blotchy).
        float cheek = exp(-folk_sq((ax - 0.044) / 0.036) - folk_sq((hp.y + 0.028) / 0.028)
                          - folk_sq((hp.z + 0.004) / 0.040));
        float nose = exp(-folk_sq(ax / 0.020) - folk_sq((hp.y + 0.026) / 0.020)
                         - folk_sq((hp.z - 0.020) / 0.028));
        float ear = smoothstep(0.056, 0.074, ax) * smoothstep(-0.050, -0.020, hp.y)
                  * (1.0 - smoothstep(0.016, 0.036, hp.y))
                  * smoothstep(-0.135, -0.090, hp.z) * (1.0 - smoothstep(-0.040, -0.014, hp.z));
        vec3 flush_mul = vec3(1.045, 0.955, 0.955);
        c = mix(c, c * flush_mul, clamp((cheek * 0.09 + nose * 0.11 + ear * 0.18) * blush_k, 0.0, 0.20));
        thin_sss = ear * 0.90;

        // Very gentle orbital darkening round the eyes (soft neutral-warm socket depth).
        float eye_ring = exp(-(folk_sq((ax - 0.033) / 0.020) + folk_sq((hp.y + 0.005) / 0.013)))
                       * smoothstep(-0.020, 0.002, hp.z);
        c *= mix(vec3(1.0), vec3(0.95, 0.92, 0.92), eye_ring * 0.12 * fine8);
        ao *= 1.0 - 0.04 * eye_ring * fine8;

        // Slight shine ONLY on forehead, nose bridge, and lips; cheeks & jaw stay matte.
        float forehead = (1.0 - smoothstep(0.028, 0.056, ax)) * smoothstep(0.018, 0.038, hp.y)
                       * (1.0 - smoothstep(0.066, 0.090, hp.y)) * smoothstep(-0.024, 0.002, hp.z);
        float nose_br = (1.0 - smoothstep(0.008, 0.016, ax)) * smoothstep(-0.032, -0.016, hp.y)
                      * (1.0 - smoothstep(0.005, 0.020, hp.y)) * smoothstep(0.006, 0.022, hp.z);
        float lip = (1.0 - smoothstep(0.016, 0.028, ax)) * exp(-folk_sq((hp.y + 0.0565) / 0.0095))
                  * smoothstep(-0.004, 0.012, hp.z);
        oil = 0.032 + 0.13 * forehead + 0.13 * nose_br + 0.28 * lip;
        float lip_line = exp(-folk_sq((hp.y + 0.0565) / 0.0018)) * lip;
        c = mix(c, c * vec3(1.08, 0.88, 0.88), lip * 0.20 * blush_k);
        c *= 1.0 - 0.14 * lip_line * fine3;
        pore_w = 1.0 - 0.65 * max(lip, eye_ring * 0.7);

        // Soft beard shadow on some clean-shaven adult men (smooth transition, warm neutral charcoal).
        if (figure == 0u && age_yrs >= 20.0 && skin_a > 0.84) {
            float brnd = rnd(own_ * 173u + ((var >> 15) * 31u) + 19u);
            float bstr = smoothstep(0.45, 0.95, brnd) * 0.14 * fine8 * smoothstep(0.84, 0.98, skin_a);
            if (bstr > 0.01) {
                float jaw = (1.0 - smoothstep(0.040, 0.062, ax))
                          * smoothstep(-0.116, -0.090, hp.y) * (1.0 - smoothstep(-0.044, -0.026, hp.y))
                          * smoothstep(-0.050, -0.020, hp.z);
                float cheek_cut = smoothstep(-0.036, -0.058, hp.y + ax * 0.34);
                float mouth_up = (1.0 - smoothstep(0.017, 0.027, ax))
                               * smoothstep(-0.050, -0.044, hp.y) * (1.0 - smoothstep(-0.038, -0.032, hp.y))
                               * smoothstep(0.002, 0.014, hp.z);
                float bmask = clamp(jaw * cheek_cut + mouth_up, 0.0, 1.0) * (1.0 - smoothstep(0.12, 0.50, lip));
                vec3 beard_tint = mix(vec3(0.76, 0.74, 0.74), vec3(0.84, 0.82, 0.82), old60);
                c = mix(c, c * beard_tint, bmask * bstr);
                pore_w += bmask * bstr * 0.8;
            }
        }

        // Bald heads & receding crowns: soft, faint warm-neutral shaved follicle shadow (zero blue/green cast).
        uint bkind = folk_bald_kind(own_, hlayer);
        if (bkind > 0u) {
            float crown_sh = smoothstep(0.035, 0.088, hp.y) * (1.0 - smoothstep(-0.11, -0.02, hp.z));
            oil = max(oil, 0.11 * crown_sh);
            float side_band = smoothstep(0.046, 0.068, ax) * smoothstep(-0.038, 0.004, hp.y)
                            * (1.0 - smoothstep(0.044, 0.084, hp.y)) * (1.0 - smoothstep(-0.028, 0.006, hp.z));
            float back_band = smoothstep(-0.024, -0.068, hp.z) * smoothstep(-0.054, -0.006, hp.y)
                            * (1.0 - smoothstep(0.056, 0.098, hp.y));
            float horse = max(side_band, back_band);
            float h_amt = (bkind == 1u ? 0.22 : 0.12) * horse * fine8;
            c = mix(c, c * vec3(0.78, 0.76, 0.76), h_amt);
            pore_w += horse * (bkind == 1u ? 0.45 : 0.22);
        }

        // Older people: subtle expression lines (45+) and very faint age spots (62+).
        float wrinkle_h = 0.0;
        if (old45 > 0.02 && fine3 > 0.005) {
            float fw = sin((hp.y - 0.032) * 300.0) * forehead;
            float cf_a = atan(hp.y + 0.002, max(ax - 0.042, 0.001));
            float cf_m = smoothstep(0.044, 0.054, ax) * (1.0 - smoothstep(0.064, 0.076, ax))
                       * exp(-folk_sq((hp.y + 0.003) / 0.012)) * smoothstep(-0.025, 0.002, hp.z);
            float cf = sin(cf_a * 11.0 + pseed) * cf_m;
            float nl_x = 0.017 + clamp((-0.026 - hp.y) * 0.42, 0.0, 0.020);
            float nl = exp(-folk_sq((ax - nl_x) / 0.0045))
                     * smoothstep(-0.072, -0.056, hp.y) * (1.0 - smoothstep(-0.030, -0.020, hp.y))
                     * smoothstep(-0.008, 0.010, hp.z);
            wrinkle_h = (fw * 0.28 + cf * 0.26 - nl * 0.54) * old45;
            float crease = clamp(-wrinkle_h, 0.0, 1.0);
            c *= 1.0 - 0.06 * crease * fine3;
            ao *= 1.0 - 0.08 * crease * fine3;
        }
        if (old60 > 0.05 && fine3 > 0.005) {
            float spot_zone = smoothstep(0.026, 0.044, ax) * smoothstep(-0.052, -0.022, hp.y)
                            * (1.0 - smoothstep(0.030, 0.050, hp.y)) * smoothstep(-0.055, -0.015, hp.z)
                            * (1.0 - eye_ring * 0.9);
            if (spot_zone > 0.02) {
                float spots = smoothstep(0.82, 0.92, noise(hp.xy * 290.0 + hp.z * 160.0 + pseed)) * spot_zone;
                c = mix(c, c * vec3(0.88, 0.81, 0.77), spots * 0.16 * old60 * fine3);
            }
        }

        if (fine3 > 0.005) {
            out_h = pore1 * 0.38 * pore_w + wrinkle_h * 0.85;
            out_bs = mix(0.052, 0.110, old45) * fine3;
            oil *= 1.0 + pore1 * 0.20 * pore_w;
        }
    } else {
        // Bare skin on body (hands, forearms, legs, neck): slightly redder knuckles, finger SSS, relief pores.
        const float SZ[4] = float[4](1.0, 1.0465, 1.2245, 1.2245);
        vec3 p = bp * SZ[figure & 3u];
        float hand = smoothstep(0.42, 0.54, abs(p.x)) * smoothstep(0.95, 1.25, p.y);
        float fingers = smoothstep(0.54, 0.66, abs(p.x)) * smoothstep(0.95, 1.25, p.y);
        float knuckle = hand * (0.45 + 0.55 * smoothstep(0.4, 0.8, sin(abs(p.x) * 165.0)));
        c = mix(c, c * vec3(1.045, 0.955, 0.955), knuckle * 0.14 * fine8);
        thin_sss = fingers * 0.85;
        if (fine3 > 0.005) {
            out_h = pore1 * 0.36;
            out_bs = 0.055 * fine3;
            oil *= 1.0 + pore1 * 0.16;
        }
    }
}

// Anatomical hairline height (hp.y) vs hp.z, matching people_face.py.
float folk_hairline_y(float z) {
    if (z < -0.10) return mix(-0.075, -0.055, clamp((z + 0.16) / 0.06, 0.0, 1.0));
    if (z < -0.075) return mix(-0.055, -0.010, (z + 0.10) / 0.025);
    if (z < -0.045) return mix(-0.010, 0.012, (z + 0.075) / 0.030);
    if (z < -0.015) return mix(0.012, 0.045, (z + 0.045) / 0.030);
    return mix(0.045, 0.062, clamp((z + 0.015) / 0.035, 0.0, 1.0));
}

// Upgraded skin lighting: matte cheeks/arms, controlled T-zone/lip/rain sheen, sky & bounce tint <= 10%,
// blood-warm redder shadows (never yellow or green), and sunlit ear/finger translucency.
vec3 light_skin_v2(Surf s, vec3 rel, vec3 flat_n, float oil, float thin_sss) {
    vec3 p = F.cam.xyz + rel, v = normalize(-rel);
    for (int k = first_room(); k < rooms_n.x; ++k) {
        int i = room_no(k);
        vec3 q = room_at(i, p);
        if (in_room(i, q)) return indoors(i, q, s, rel, vec3(-1.0)) + s.c * room_knee(room_air(i, q, room_way(i, -s.n))) * vec3(0.16, 0.048, 0.027) * s.ao;
    }
    vec3 beside;
    int nearest = nearest_room(p, beside);
    if (nearest >= 0) return indoors(nearest, beside, s, rel, vec3(-1.0)) + s.c * room_knee(room_air(nearest, beside, room_way(nearest, -s.n))) * vec3(0.16, 0.048, 0.027) * s.ao;
    float open_ = openness(p + flat_n * 1700.0);
    float ndl = dot(s.n, F.sun.xyz), soft = dot(normalize(mix(s.n, flat_n, 0.62)), F.sun.xyz);
    float sh = soft > -0.35 && F.sun.w > 0.01 ? sunlight(rel, flat_n) * F.sun.w : 0.0;
    vec3 warm = city_warm(F.hour.y), sky = city_sky(), ground = city_ground();
    vec3 lit_ = max(vec3(0.0), (vec3(mix(ndl, soft, 0.85), mix(ndl, soft, 0.45), ndl)
                                + vec3(0.20, 0.095, 0.050)) / vec3(1.20, 1.095, 1.050));
    vec3 deep = pow(vec3(max(s.ao, 0.02)), vec3(0.76, 0.93, 0.98));
    vec3 amb = city_fill(s.n.y, open_, deep, sky, ground);
    vec3 off = vec3(0.0);
    float there = 0.0;
    if (F.field.w > 0.0) {
        float sees;
        vec3 e = bounced(p, s.n, normalize(mix(reflect(-v, s.n), s.n, 0.35)), there, sees, off);
        amb = mix(amb, e * deep * mix(vec3(0.62), vec3(1.0), deep), there);
        warm = sunny();
    }
    // Sky blue and ground/wall bounce may tint skin fill by at most a tenth (10%).
    // Blood under the skin makes shadows warmer and slightly redder, never yellow or green.
    float amb_y = dot(amb, vec3(0.2126, 0.7152, 0.0722));
    amb = mix(vec3(amb_y), amb, 0.10);
    float shade_w = 1.0 - clamp(sh * max(soft, 0.0), 0.0, 1.0);
    amb *= mix(vec3(1.0), vec3(1.045, 0.978, 0.970), shade_w * (1.0 - 0.50 * F.hour.x));

    vec3 lamp_n = normalize(mix(s.n, vec3(0.0, 0.55, 0.0) + v * 0.45, 0.48));
    vec3 shine, lamps = lamps_at(p, lamp_n, v, mix(0.68, 0.28, oil), shine) * 1.18;
    if (F.beams.x > 0u) lamps += beams_at(p, s.n, v, 0.62, shine);
    vec3 c = s.c * (amb + warm * lit_ * sh * (1.0 - 0.85 * grey()) + lamps);

    // Light through ears and fingers against the sun (backlit translucency).
    if (thin_sss > 0.01 && F.sun.w > 0.05) {
        float sun_back = pow(clamp(dot(v, -F.sun.xyz), 0.0, 1.0), 2.8);
        float wrap_back = clamp(dot(-flat_n, F.sun.xyz) * 0.55 + 0.55, 0.0, 1.0);
        float lum_s = dot(s.c, vec3(0.2126, 0.7152, 0.0722));
        float trans_k = mix(0.45, 1.0, smoothstep(0.04, 0.26, lum_s));
        c += warm * vec3(0.92, 0.21, 0.065) * s.c * thin_sss * sun_back * wrap_back
           * mix(F.sun.w,sh*.5,F.disc.w) * (1.0 - 0.82 * grey()) * trans_k * (0.45 + 0.55 * open_) * 1.35;
    }

    vec3 h = normalize(v + F.sun.xyz);
    float nh = max(dot(s.n, h), 0.0);
    float nv = clamp(dot(v, s.n), 0.0, 1.0);
    float rain_film = F.wet.y * 0.48 * smoothstep(-0.15, 0.65, flat_n.y);
    float damp = clamp(oil + rain_film, 0.0, 1.0);
    float fr = 0.022 + 0.22 * pow(1.0 - nv, 5.0) * (0.24 + 0.76 * damp);
    float lobe_soft = pow(nh, 18.0) * (0.12 + 0.46 * damp);
    float lobe_crisp = pow(nh, mix(52.0, 140.0, damp)) * (0.28 + 4.2 * damp * damp);
    c += warm * sh * max(ndl, 0.0) * fr * (lobe_soft + lobe_crisp) * (1.0 - grey());
    c += shine * fr * (0.65 + 1.5 * damp);
    vec3 r = reflect(-v, s.n);
    vec3 env = mix(mix(ground * 1.4, heavens(r), smoothstep(-0.1, 0.35, r.y)) * (0.25 + 0.75 * open_), off, there);
    // Keep grazing environment reflection nearly neutral (<= 10% tint) so blue sky / green bounce never tints shaded cheeks.
    float env_y = dot(env, vec3(0.2126, 0.7152, 0.0722));
    env = mix(vec3(env_y), env, 0.10);
    c += env * fr * mix(0.06, 0.42, damp) * s.ao * s.ao;
    return c;
}
)GLSL"
R"GLSL(
// ---- 2. EYES: warm off-white sclera, darker in corners & under upper lid, dark iris rim, small wet highlight.
void folk_eye_prep(inout Surf s, vec3 f_rgb, vec3 bp, uint figure, float far) {
    vec3 eye_mid; float hscale, ex;
    folk_head_frame(figure, eye_mid, hscale, ex);
    vec3 ec = vec3(bp.x >= 0.0 ? ex : -ex, eye_mid.y, eye_mid.z);
    vec3 en = normalize(bp - ec + vec3(0.0, 0.0, 1e-4));
    vec3 tex_c = f_rgb * f_rgb;
    float lum = dot(tex_c, vec3(0.2126, 0.7152, 0.0722));
    float scl = smoothstep(0.18, 0.36, lum);
    vec3 col = mix(tex_c * 0.92, min(tex_c * vec3(0.84, 0.81, 0.77), vec3(0.56, 0.54, 0.51)), scl);
    float fine8 = 1.0 - smoothstep(4.5, 8.0, far);
    float lid_sh = 1.0 - 0.56 * smoothstep(-0.02, 0.54, en.y);
    float corner = smoothstep(0.28, 0.78, abs(en.x));
    float low_sh = 1.0 - 0.24 * smoothstep(-0.32, -0.78, en.y);
    col = mix(col, col * vec3(1.06, 0.86, 0.84), corner * scl * 0.42 * fine8);
    col *= lid_sh * (1.0 - 0.40 * corner) * low_sh;
    float limbal = exp(-folk_sq((lum - 0.22) / 0.062));
    col *= 1.0 - 0.58 * limbal * fine8;
    float iris_in = (1.0 - scl) * smoothstep(0.025, 0.12, lum);
    col *= 1.0 + 0.22 * iris_in * smoothstep(0.15, -0.35, en.y) * fine8;
    s.c = col;
    s.rough = 0.09;
    s.ao = max(s.ao * 0.85, 0.42) * mix(0.62, 1.0, lid_sh);
}
vec3 folk_eye_glint(vec3 c, vec3 s_c, vec3 n, vec3 rel) {
    c += s_c * mix(vec3(0.055, 0.058, 0.064), vec3(0.008, 0.009, 0.012), F.hour.x);
    vec3 v = normalize(-rel);
    vec3 h_sun = normalize(v + normalize(F.sun.xyz + vec3(0.0, 0.22, 0.0)));
    vec3 h_sky = normalize(v + normalize(vec3(0.14, 0.72, 0.22)));
    float glint_sun = pow(max(dot(n, h_sun), 0.0), 620.0) * F.sun.w * (1.0 - 0.75 * grey()) * 4.2;
    float glint_sky = pow(max(dot(n, h_sky), 0.0), 260.0) * mix(0.55, 0.10, F.hour.x);
    c += vec3(1.12, 1.06, 0.96) * glint_sun + vec3(0.76, 0.79, 0.83) * glint_sky;
    return c;
}

// ---- 3. HAIR: pole-free 3D growth-aligned strands, darker roots & depth, narrow white-gold strand
//         highlights, natural honey/ash/straw blonds, red-free browns, blue-free greys.
void folk_hair_coords(vec3 hp, uint own_, out float sc, out float sf) {
    float seed = float(own_ & 63u) * 2.31;
    vec3 nh = normalize(hp - vec3(0.0, 0.015, -0.055) + vec3(0.0, 1e-4, 0.0));
    float wz = nh.z * nh.z;
    float wxy = 1.0 - wz;
    float wave = sin(hp.y * 48.0 + seed) * 0.0022;
    float u_fb = (hp.x + wave) * 430.0 + seed;
    float v_fb = hp.y * 26.0;
    float u_sc = (hp.z + 0.055 + wave) * 430.0 + seed * 1.3 + 7.1;
    float v_sc = (hp.y - abs(hp.x) * 0.62) * 26.0;
    sc = wz * noise(vec2(u_fb, v_fb)) + wxy * noise(vec2(u_sc, v_sc));
    sf = wz * noise(vec2(u_fb * 2.15 + 19.0, v_fb * 1.7)) + wxy * noise(vec2(u_sc * 2.15 + 31.0, v_sc * 1.7));
}
vec3 folk_hair_tangent(vec3 n, vec3 hp) {
    vec3 down_world = normalize(vec3(hp.x * 0.38, -1.0, (hp.z + 0.055) * 0.35));
    vec3 t = down_world - n * dot(down_world, n);
    float l = length(t);
    return l > 1e-4 ? t / l : normalize(cross(n, vec3(0.1, 0.0, 1.0)));
}
void folk_hair_surface(inout Surf s, vec3 n, vec3 hp, float sc, float sf, uint figure,
                       uint own_, uint hlayer, float far, float root_w, float hair_cov, bool is_card,
                       out vec3 T_hair, out float out_h, out float out_bs) {
    T_hair = folk_hair_tangent(n, hp);
    out_h = 0.0;
    out_bs = 0.0;
    float cov = clamp(hair_cov, 0.0, 1.0);
    float fine8 = (1.0 - smoothstep(5.2, 8.2, far)) * cov;
    float fine3 = 1.0 - smoothstep(1.5, 3.8, far);
    float age_yrs = folk_age(own_, hlayer, figure);
    float old45 = smoothstep(46.0, 66.0, age_yrs);
    float damp = F.wet.y;

    // Darker, warmer roots and interior depth (rich honey/walnut depth, never pale or olive-green!).
    float depth_w = clamp(root_w * cov, 0.0, 1.0);
    s.c *= mix(vec3(1.0), vec3(0.50, 0.42, 0.33), depth_w);

    if (fine8 > 0.001) {
        float clump = 0.78 + 0.38 * sc + 0.12 * (sf - 0.5);
        s.c *= mix(1.0, clump, fine8 * (0.88 + 0.12 * damp));
        out_h = sc * 0.58 + sf * 0.42;
        out_bs = (is_card ? 0.22 : 0.16) * fine8 * (0.65 + 0.35 * fine3);

        // Pole-free continuous silver strands from 45 on, strongest at temples (warm-neutral silver, zero blue).
        if (old45 > 0.02) {
            float lum = dot(s.c, vec3(0.2126, 0.7152, 0.0722));
            if (lum < 0.24) {
                float seed = float(own_ & 63u) * 2.31;
                vec3 nh = normalize(hp - vec3(0.0, 0.015, -0.055) + vec3(0.0, 1e-4, 0.0));
                float wz = nh.z * nh.z;
                float u_fb = hp.x * 580.0 + seed * 3.1;
                float u_sc = (hp.z + 0.055) * 580.0 + seed * 3.7 + 11.0;
                float strand_id = wz * noise(vec2(u_fb, hp.y * 5.0))
                                + (1.0 - wz) * noise(vec2(u_sc, (hp.y - abs(hp.x) * 0.62) * 5.0));
                float temple = smoothstep(0.050, 0.068, abs(hp.x))
                             * smoothstep(-0.068, -0.020, hp.z) * (1.0 - smoothstep(0.032, 0.065, hp.y));
                float thr = 0.82 - 0.22 * old45 - 0.14 * temple;
                float grey_s = smoothstep(thr, thr + 0.09, strand_id);
                vec3 silver = vec3(0.32, 0.305, 0.282) * (0.86 + 0.20 * sc) * mix(1.0, 0.68, depth_w);
                s.c = mix(s.c, silver, grey_s * fine8 * (0.24 + 0.34 * old45));
            }
        }
    }
    s.c *= mix(1.0, 1.0 - 0.12 * damp, cov);
    // Luminance-preserving cap (NEVER per-channel red clip that turns blond green-yellow!).
    s.c = max(s.c, vec3(0.015, 0.013, 0.011));
    float hlum = dot(s.c, vec3(0.2126, 0.7152, 0.0722));
    if (hlum > 0.54) s.c *= 0.54 / hlum;
    s.rough = mix(0.68, 0.42, damp);
}
// Eyebrows & painted beard/moustache: clean isotropic short hair (zero contour edges!).
void folk_facial_hair(inout Surf s, vec3 hp, uint own_, float age_yrs, float far, float hair_cov, bool is_brow) {
    float fine3 = (1.0 - smoothstep(1.2, 3.2, far)) * clamp(hair_cov, 0.0, 1.0);
    float damp = F.wet.y;
    if (fine3 > 0.005) {
        if (is_brow) {
            float g = noise(vec2(hp.x * 180.0 + float(own_ & 31u), hp.y * 820.0)) - 0.5;
            s.c *= 1.0 + g * 0.10 * fine3;
        } else {
            float b = noise(vec2(hp.x * 840.0 + hp.z * 520.0 + float(own_ & 31u), hp.y * 840.0));
            s.c *= mix(1.0, 0.92 + 0.16 * b, fine3);
            float old52 = smoothstep(50.0, 68.0, age_yrs);
            if (old52 > 0.05 && dot(s.c, vec3(0.2126, 0.7152, 0.0722)) < 0.22) {
                float sp = smoothstep(0.76 - 0.22 * old52, 0.86 - 0.22 * old52, b);
                s.c = mix(s.c, vec3(0.32, 0.305, 0.285), sp * 0.36 * old52 * fine3);
            }
        }
    }
    s.c *= mix(1.0, 1.0 - 0.10 * damp, clamp(hair_cov, 0.0, 1.0));
    s.c = max(s.c, vec3(0.016, 0.014, 0.012));
    float flum = dot(s.c, vec3(0.2126, 0.7152, 0.0722));
    if (flum > 0.55) s.c *= 0.55 / flum;
    s.rough = is_brow ? 0.78 : 0.80;
}
// Prevent blue sky & green foliage ambient in light() from turning blond green-yellow or grey blue.
vec3 folk_hair_neutral(vec3 lit_c, vec3 alb) {
    vec3 irr = lit_c / max(alb, vec3(0.015));
    float irr_y = dot(irr, vec3(0.2126, 0.7152, 0.0722));
    float is_warm = smoothstep(-0.02, 0.18, (irr.r - irr.b) / max(irr_y, 0.05));
    vec3 irr_clean = mix(vec3(irr_y), irr, mix(0.08, 0.60, is_warm));
    float is_blond = smoothstep(0.06, 0.22, alb.r - alb.b) * smoothstep(0.14, 0.32, alb.r);
    irr_clean.g = min(irr_clean.g, irr_clean.r * mix(0.995, 0.960, is_blond));
    irr_clean.b = min(irr_clean.b, irr_clean.r * 1.005);
    return alb * irr_clean;
}
// Narrow white-gold anisotropic highlight along the strands (< 9 m), zero blue sky cast.
vec3 folk_hair_sheen(vec3 base_c, vec3 n, vec3 T_hair, vec3 rel, float sc, float sf, float ao, float far) {
    if (far >= 9.0) return vec3(0.0);
    float fine9 = 1.0 - smoothstep(5.5, 9.0, far);
    vec3 v = normalize(-rel);
    float damp = F.wet.y;
    vec3 T1 = normalize(T_hair + n * (-0.08 + (sc - 0.5) * 0.14));
    vec3 T2 = normalize(T_hair + n * (0.14 + (sc - 0.5) * 0.16));
    vec3 warm = city_warm(F.hour.y);
    float sun_vis = F.sun.w * (1.0 - 0.80 * grey()) * smoothstep(-0.15, 0.35, dot(n, F.sun.xyz));
    vec3 H = normalize(v + F.sun.xyz);
    float d1 = dot(T1, H), d2 = dot(T2, H);
    float s1 = sqrt(max(0.0, 1.0 - d1 * d1));
    float s2 = sqrt(max(0.0, 1.0 - d2 * d2));
    // Crisp narrow white-gold ribbons broken along individual strands.
    float strand_glint = 0.22 + 1.38 * pow(smoothstep(0.24, 0.86, sf * 0.70 + sc * 0.30), 1.6);
    float is_blond = smoothstep(0.06, 0.22, base_c.r - base_c.b) * smoothstep(0.14, 0.32, base_c.r);
    vec3 wg_col = mix(vec3(1.00, 0.96, 0.89), vec3(1.06, 0.97, 0.82), is_blond);
    float p1 = pow(s1, mix(165.0, 240.0, damp)) * (0.30 + 0.20 * damp) * strand_glint;
    float p2 = pow(s2, 52.0) * 0.09;
    vec3 spec = warm * sun_vis * (wg_col * p1 + (base_c * vec3(1.14, 0.96, 0.84) + vec3(0.010)) * p2);
    // Narrow neutral-warm overhead sheen in shade & rain (never blue city_sky() cast!).
    float sky_y = dot(city_sky(), vec3(0.2126, 0.7152, 0.0722));
    vec3 Hsky = normalize(v + vec3(0.0, 0.92, 0.38));
    float d_sky = dot(T1, Hsky);
    float s_sky = sqrt(max(0.0, 1.0 - d_sky * d_sky));
    spec += vec3(sky_y) * wg_col * pow(s_sky, mix(115.0, 175.0, damp)) * (0.20 + 0.14 * damp) * strand_glint;
    float rim = pow(max(0.0, 1.0 - abs(dot(n, v))), 2.8) * max(0.0, dot(-F.sun.xyz, v));
    spec += (base_c * vec3(1.12, 0.96, 0.84) + vec3(0.018, 0.015, 0.010)) * warm * rim * F.sun.w * (1.0 - 0.75 * grey()) * 0.32;
    return spec * (ao * ao) * fine9;
}
)GLSL"
R"GLSL(
// ---- 4. CLOTH: 6 weaves visible at 1 m (fwidth thread-size gated: full > 3 px/thread, gone < 1.5),
//         folds at elbow/waist/knee/hem, seams, buttons, thick collar, worn 1997 colours, mud on boots.
int folk_fabric(uint layer, int part_id, uint prints, uint how_flags, uint seed) {
    if (part_id == 2) return 0;
    if ((prints & 15u) == 7u || (prints >> 4) == 7u) return 6;
    if ((prints & 15u) == 8u) return 3;
    if ((prints & 15u) == 12u) return 6;
    if ((prints & 15u) == 9u) return 5;
    if (part_id == 3) {
        if (layer == 6u || layer == 8u || layer == 15u || layer == 22u || layer == 23u || layer == 25u
            || layer == 35u || layer == 36u || layer == 39u || layer == 40u) return 1;
        if (layer == 0u || layer == 2u || layer == 4u || layer == 9u || layer == 14u || layer == 24u
            || layer == 26u || layer == 28u || layer == 34u) return ((seed & 3u) == 0u) ? 4 : 1;
        if (layer == 1u || layer == 3u || layer == 13u) return ((seed & 1u) == 0u) ? 4 : 2;
        return 2;
    }
    if (layer == 5u || layer == 2u || layer == 16u || layer == 17u) return 6;
    if (layer == 9u || layer == 34u || layer == 3u || layer == 4u || layer == 8u
        || layer == 12u || layer == 19u || layer == 20u) return 5;
    if (layer == 6u) return 1;
    if (layer == 0u || layer == 14u || layer == 23u || layer == 28u) return 3;
    if ((how_flags & COLD) != 0u) return (layer == 9u || layer == 34u) ? 5 : 2;
    if (layer == 1u || layer == 7u || layer == 10u || layer == 21u || layer == 25u || layer == 27u
        || layer == 30u || layer == 31u || layer == 32u || layer == 33u) return 2;
    if (layer == 24u || layer == 26u) return ((seed & 1u) == 0u) ? 4 : 5;
    return 0;
}
void folk_cloth_detail(inout Surf s, vec3 flat_n, vec3 p, uint layer, int part_id, uint prints,
                       uint how_flags, uint own_, float far, float collar_fit) {
    float damp = F.wet.y;
    bool is_work = (how_flags & (1u << 29)) != 0u;
    int fab = folk_fabric(layer, part_id, prints, how_flags, own_);

    if (part_id == 4 || part_id == 7) {
        s.rough = mix(0.46, 0.22, damp);
    } else {
        const float ROUGH[7] = float[7](0.84, 0.87, 0.92, 0.91, 0.85, 0.54, 0.42);
        s.rough = ROUGH[fab];
        if (damp > 0.05) {
            float wet_drop = (fab == 5 || fab == 6) ? 0.24 : 0.08;
            s.rough = max(0.20, s.rough - wet_drop * damp);
        }
    }

    // Compute screen-space thread coordinate derivatives in uniform control flow (zero seam/collar artifacts).
    vec2 gu = vec2(p.x + p.z * 0.65, p.y);
    float fw_x = fwidth(gu.x), fw_y = fwidth(gu.y), fw_d = fwidth(gu.x + gu.y);

    if (far < 8.5) {
        float fine8 = 1.0 - smoothstep(5.5, 8.0, far);
        float fine4 = 1.0 - smoothstep(1.6, 4.2, far);
        float ax = abs(p.x);
        float cloth_h = 0.0, cloth_bs = 0.0;
        const float TWO_PI = 6.2831853;

        if (part_id == 4) {
            // Boots & shoes: fwidth-gated leather grain + ankle flex creases and mud along lower 6 cm.
            if (fine4 > 0.005) {
                float vg = folk_tvis(max(fw_x, fw_y) * 240.0) * fine4;
                float grain = vg > 0.005 ? (noise(gu * 240.0) - 0.5) * vg : 0.0;
                float ankle_fold = sin(p.y * 185.0) * smoothstep(0.05, 0.09, p.y) * (1.0 - smoothstep(0.16, 0.24, p.y));
                cloth_h = grain * 0.28 + ankle_fold * 0.45 * fine4;
                cloth_bs = 0.26 * fine4;
                s.c *= 1.0 + 0.10 * grain;
            }
            float low = 1.0 - smoothstep(0.012, 0.068 + 0.025 * damp, p.y);
            if (low > 0.01) {
                float spat = smoothstep(0.32, 0.72, noise(gu * 55.0 + float(own_ & 31u)));
                float mud = low * (0.44 + 0.56 * spat) * (is_work ? 0.85 : 0.58 + 0.30 * damp);
                vec3 mud_col = mix(vec3(0.095, 0.078, 0.060), vec3(0.042, 0.036, 0.028), damp);
                s.c = mix(s.c, mud_col, mud * fine8 * 0.72);
                s.rough = mix(s.rough, 0.92, mud * fine8 * 0.75);
            }
        } else {
            float weave_h = 0.0, weave_c = 0.0, seam_h = 0.0, seam_ao = 1.0;

            // 1) Screen-space fwidth-filtered weaves: full > 3 px/thread, gone < 1.5 px/thread (zero moire/shimmer).
            if (fine4 > 0.005) {
                if (fab == 1) {
                    // Denim twill: 45 deg diagonal twill + fwidth-gated weft slub + soft thigh fade
                    float vt = folk_tvis(fw_d * 200.0) * fine4;
                    float vs = folk_tvis(max(fw_x * 75.0, fw_y * 260.0)) * fine4;
                    float twill = vt > 0.005 ? sin((gu.x + gu.y) * (200.0 * TWO_PI)) : 0.0;
                    float slub = vs > 0.005 ? (noise(vec2(gu.x * 75.0, gu.y * 260.0)) - 0.5) : 0.0;
                    weave_h = twill * 0.36 * (vt * vt) + slub * 0.24 * (vs * vs);
                    weave_c = twill * 0.048 * vt + slub * 0.072 * vs;
                    float thigh_fade = smoothstep(0.38, 0.62, p.y) * (1.0 - smoothstep(0.68, 0.86, p.y))
                                     * smoothstep(0.0, 0.08, p.z);
                    s.c *= 1.0 + 0.10 * thigh_fade * fine4;
                } else if (fab == 2) {
                    // Wool / tweed: smooth sinusoidal herringbone + yarn fuzz (fwidth-gated on both axes)
                    float vz = folk_tvis(fw_x * 155.0 + fw_y * 95.0) * fine4;
                    float vf = folk_tvis(max(fw_x, fw_y) * 165.0) * fine4;
                    float zig = vz > 0.005 ? sin((gu.x * 155.0 + sin(gu.y * 210.0) * 0.26) * TWO_PI) : 0.0;
                    float fuzz = vf > 0.005 ? (noise(gu * 165.0) - 0.5) : 0.0;
                    weave_h = zig * 0.24 * (vz * vz) + fuzz * 0.34 * (vf * vf);
                    weave_c = zig * 0.038 * vz + fuzz * 0.080 * vf;
                } else if (fab == 3) {
                    // Knitted ribs: vertical wales + smooth stitch loops
                    float vw = folk_tvis(fw_x * 115.0) * fine4;
                    float vl = folk_tvis(max(fw_x * 115.0, fw_y * 155.0)) * fine4;
                    float wale = vw > 0.005 ? sin(gu.x * (115.0 * TWO_PI)) : 0.0;
                    float loop = vl > 0.005 ? sin(gu.y * (155.0 * TWO_PI) + cos(gu.x * (115.0 * TWO_PI)) * 0.7) : 0.0;
                    weave_h = wale * 0.56 * (vw * vw) + loop * 0.20 * (vl * vl);
                    weave_c = wale * 0.082 * vw + loop * 0.030 * vl;
                    s.ao *= 1.0 - 0.08 * vw * max(-wale, 0.0);
                } else if (fab == 4) {
                    // Corduroy: tight vertical velvet wales
                    float vc = folk_tvis(fw_x * 160.0) * fine4;
                    float wale = vc > 0.005 ? sin(gu.x * (160.0 * TWO_PI)) : 0.0;
                    weave_h = wale * 0.62 * (vc * vc);
                    weave_c = wale * 0.088 * vc;
                    s.ao *= 1.0 - 0.09 * vc * max(-wale, 0.0);
                } else if (fab == 5) {
                    // Waxed cotton: tight canvas cross-weave + low-freq wax patina
                    float vx = folk_tvis(fw_x * 185.0) * fine4;
                    float vy = folk_tvis(fw_y * 185.0) * fine4;
                    float gx = vx > 0.005 ? sin(gu.x * (185.0 * TWO_PI)) : 0.0;
                    float gy = vy > 0.005 ? sin(gu.y * (185.0 * TWO_PI)) : 0.0;
                    float patina = noise(gu * 26.0 + float(own_ & 31u)) - 0.5;
                    weave_h = (gx * (vx * vx) + gy * (vy * vy)) * 0.20 + patina * 0.18 * fine4;
                    weave_c = (gx * vx * gy * vy) * 0.026 + patina * 0.075 * fine4;
                } else if (fab == 6) {
                    // Nylon: fine ripstop micro-grid (uniform fwidth anti-aliasing + thread gate)
                    float vx = folk_tvis(fw_x * 150.0) * fine4;
                    float vy = folk_tvis(fw_y * 150.0) * fine4;
                    float fx = abs(fract(gu.x * 150.0) - 0.5) * 2.0;
                    float fy = abs(fract(gu.y * 150.0) - 0.5) * 2.0;
                    float rx = vx > 0.005 ? (clamp((0.16 - fx) / max(fw_x * 600.0, 1e-4) + 0.5, 0.0, 1.0) - 0.16) : 0.0;
                    float ry = vy > 0.005 ? (clamp((0.16 - fy) / max(fw_y * 600.0, 1e-4) + 0.5, 0.0, 1.0) - 0.16) : 0.0;
                    weave_h = (rx * (vx * vx) + ry * (vy * vy)) * 0.28;
                    weave_c = (rx * vx + ry * vy) * 0.034;
                } else {
                    // Cotton poplin (shirts & blouses): fine cross-weave, cleanly fades out on collars/shoulders
                    float vx = folk_tvis(fw_x * 220.0) * fine4;
                    float vy = folk_tvis(fw_y * 220.0) * fine4;
                    float px = vx > 0.005 ? sin(gu.x * (220.0 * TWO_PI)) : 0.0;
                    float py = vy > 0.005 ? sin(gu.y * (220.0 * TWO_PI)) : 0.0;
                    weave_h = (px * (vx * vx) + py * (vy * vy)) * 0.15;
                    weave_c = (px * vx + py * vy) * 0.018;
                }

                // Trouser outer side seam
                if (part_id == 3 && p.y > 0.10 && p.y < 0.92) {
                    float sdist = abs(p.z + 0.015);
                    float side_e = smoothstep(0.11, 0.15, ax) * exp(-folk_sq(sdist / 0.0045));
                    seam_h -= side_e * 0.65;
                    seam_ao *= 1.0 - 0.16 * side_e;
                    if (fab == 1) s.c *= 1.0 + 0.10 * exp(-folk_sq((sdist - 0.005) / 0.003)) * smoothstep(0.11, 0.15, ax) * fine4;
                }
                // Placket & buttons ONLY on coats, jackets, blazers, corduroy, waxed cotton, and collared shirts
                bool buttoned = (part_id == 1) && (fab == 2 || fab == 4 || fab == 5 || (fab == 0 && (how_flags & SUMMER) == 0u))
                              && (prints & 15u) != 7u;
                if (buttoned && p.z > 0.045 && p.y > 0.86 && p.y < 1.36 && collar_fit < 0.18) {
                    float plak = exp(-folk_sq((p.x - 0.016) / 0.0032));
                    seam_h -= plak * 0.52;
                    seam_ao *= 1.0 - 0.17 * plak;
                    float by = fract((p.y - 0.88) / 0.092) * 0.092 - 0.046;
                    float br = length(vec2(p.x - 0.004, by));
                    float bw = max(0.0014, fw_x + fw_y);
                    float btn = 1.0 - smoothstep(0.0054 - bw, 0.0066 + bw, br);
                    float btn_rim = exp(-folk_sq((br - 0.0068) / 0.0022));
                    if (btn > 0.01) {
                        vec3 btn_c = mix(s.c * 0.48 + vec3(0.025), vec3(0.14, 0.11, 0.08), 0.35);
                        s.c = mix(s.c, btn_c, btn * fine4);
                        s.rough = mix(s.rough, 0.32, btn * fine4);
                        seam_h += btn * sqrt(max(0.0, 1.0 - folk_sq(br / 0.0068))) * 1.35;
                    }
                    seam_ao *= 1.0 - 0.22 * btn_rim * fine4;
                }
                // Collar thickness & underside contact shadow
                float neck_ring = smoothstep(0.04, 0.28, collar_fit) * (1.0 - smoothstep(0.32, 0.68, collar_fit));
                if (neck_ring > 0.01) {
                    seam_h += neck_ring * 0.82;
                    seam_ao *= 1.0 - 0.24 * smoothstep(0.22, 0.48, collar_fit) * (1.0 - smoothstep(0.48, 0.72, collar_fit));
                }
            }

            // 2) Structural folds at elbow, waist, knee, and hem (normal shape + soft shadow, < 8 m).
            float warp = noise(gu * 16.0 + float(own_ & 63u) * 1.3) * 2.2;
            float elbow_m = smoothstep(0.24, 0.34, ax) * smoothstep(1.06, 1.18, p.y) * (1.0 - smoothstep(1.28, 1.38, p.y));
            float elbow_f = sin((p.y * 58.0 + ax * 42.0) + warp) * elbow_m;
            float waist_m = (1.0 - smoothstep(0.18, 0.26, ax)) * smoothstep(0.84, 0.92, p.y) * (1.0 - smoothstep(1.00, 1.10, p.y));
            float waist_f = sin(p.y * 54.0 + warp * 1.1) * waist_m;
            float knee_m = float(part_id == 3) * smoothstep(0.36, 0.44, p.y) * (1.0 - smoothstep(0.54, 0.63, p.y));
            float knee_f = sin(p.y * 62.0 - p.z * 28.0 + warp) * knee_m;
            float hem_m = (float(part_id == 1) * smoothstep(0.68, 0.76, p.y) * (1.0 - smoothstep(0.84, 0.92, p.y)))
                        + (float(part_id == 3) * smoothstep(0.06, 0.13, p.y) * (1.0 - smoothstep(0.20, 0.28, p.y)));
            float hem_f = sin((part_id == 1 ? gu.x * 48.0 : p.y * 70.0) + warp) * hem_m;
            float fold_h = elbow_f * 0.55 + waist_f * 0.42 + knee_f * 0.58 + hem_f * 0.36;

            if (part_id == 3 && damp > 0.05 && p.y < 0.16) {
                s.c *= 1.0 - 0.24 * (1.0 - smoothstep(0.04, 0.15, p.y)) * damp;
            }

            cloth_h = weave_h * 0.34 + fold_h * 0.65 + seam_h * 0.55 * fine4;
            cloth_bs = 0.35 * fine8;
            s.c *= 1.0 + weave_c;
            s.ao *= mix(1.0, (1.0 - 0.18 * clamp(-fold_h, 0.0, 1.0)) * seam_ao, fine8);
        }
        s.n = folk_bump(s.n, cloth_h, cloth_bs);
    }

    if (damp > 0.05 && flat_n.y > 0.15) {
        s.c *= 1.0 - 0.14 * damp * smoothstep(0.15, 0.75, flat_n.y);
    }
    s.c = clamp(s.c, vec3(0.018), vec3(0.58));
    s.emit = vec3(0.0);
}
// Ultra-lightweight (< 9 m, zero lamp loop) wet-film grazing glint for umbrellas & slick rainwear.
vec3 folk_rain_glint(vec3 n, vec3 rel, float rough, float ao, float far, bool is_umbrella) {
    float damp = F.wet.y;
    if (damp < 0.06 || far >= 9.0) return vec3(0.0);
    float slick = is_umbrella ? 1.0 : smoothstep(0.55, 0.22, rough);
    if (slick < 0.02) return vec3(0.0);
    float nv = clamp(dot(normalize(-rel), n), 0.0, 1.0);
    float fr = 0.03 + 0.32 * pow(1.0 - nv, 4.0);
    float fine9 = 1.0 - smoothstep(5.5, 9.0, far);
    return city_sky() * fr * damp * slick * (is_umbrella ? 0.55 : 0.28) * ao * fine9 * (0.45 + 0.55 * max(n.y, 0.0));
}
)GLSL"
