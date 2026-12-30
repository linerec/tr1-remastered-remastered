R"GLSL(
// ---- cars, vans, buses: paint clearcoat, glass, optics, SDF plates, trim, contact shadow (car_look.inl)

float car_sd_seg(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0., 1.);
    return length(pa - ba * h);
}

float car_sd_box(vec2 p, vec2 c, vec2 b) {
    vec2 q = abs(p - c) - b;
    return length(max(q, 0.)) + min(max(q.x, q.y), 0.);
}

// Crisp UK Charles Wright style vector SDF glyph (0..9, 10..35 = A..Z) in [0..5] x [0..7] cell.
float car_sdf_glyph(uint g, vec2 p) {
    float d = 1e3;
    float r = .42;
    if (g == 0u || g == 24u) { // 0, O
        d = abs(car_sd_box(p, vec2(2.5, 3.5), vec2(1.42, 2.32)) - .68);
        return d - r;
    }
    if (g == 1u) { // 1
        d = min(d, car_sd_seg(p, vec2(2.7, .6), vec2(2.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.4, 5.4), vec2(2.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.3, .6), vec2(4.0, .6)));
        return d - r;
    }
    if (g == 2u) { // 2
        d = min(d, car_sd_seg(p, vec2(.9, 5.5), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(3.4, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.4, 6.4), vec2(4.1, 5.5)));
        d = min(d, car_sd_seg(p, vec2(4.1, 5.5), vec2(4.1, 4.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 4.4), vec2(.9, .7)));
        d = min(d, car_sd_seg(p, vec2(.9, .65), vec2(4.2, .65)));
        return d - r;
    }
    if (g == 3u) { // 3
        d = min(d, car_sd_seg(p, vec2(.9, 5.7), vec2(1.6, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.6, 6.4), vec2(3.4, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.4, 6.4), vec2(4.1, 5.6)));
        d = min(d, car_sd_seg(p, vec2(4.1, 5.6), vec2(4.1, 4.3)));
        d = min(d, car_sd_seg(p, vec2(4.1, 4.3), vec2(3.3, 3.6)));
        d = min(d, car_sd_seg(p, vec2(2.0, 3.6), vec2(3.3, 3.6)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.6), vec2(4.1, 2.9)));
        d = min(d, car_sd_seg(p, vec2(4.1, 2.9), vec2(4.1, 1.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.4), vec2(3.4, .6)));
        d = min(d, car_sd_seg(p, vec2(3.4, .6), vec2(1.6, .6)));
        d = min(d, car_sd_seg(p, vec2(1.6, .6), vec2(.9, 1.3)));
        return d - r;
    }
    if (g == 4u) { // 4
        d = min(d, car_sd_seg(p, vec2(3.5, .6), vec2(3.5, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.5, 6.4), vec2(.8, 2.3)));
        d = min(d, car_sd_seg(p, vec2(.8, 2.3), vec2(4.3, 2.3)));
        return d - r;
    }
    if (g == 5u) { // 5
        d = min(d, car_sd_seg(p, vec2(4.0, 6.4), vec2(1.1, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.1, 6.4), vec2(1.0, 3.8)));
        d = min(d, car_sd_seg(p, vec2(1.0, 3.8), vec2(3.3, 3.8)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.8), vec2(4.1, 3.0)));
        d = min(d, car_sd_seg(p, vec2(4.1, 3.0), vec2(4.1, 1.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.4), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(1.5, .6)));
        d = min(d, car_sd_seg(p, vec2(1.5, .6), vec2(.9, 1.3)));
        return d - r;
    }
    if (g == 6u) { // 6
        d = min(d, car_sd_seg(p, vec2(3.9, 5.7), vec2(3.2, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.2, 6.4), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(.9, 5.4)));
        d = min(d, car_sd_seg(p, vec2(.9, 5.4), vec2(.9, 1.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 1.5), vec2(1.7, .6)));
        d = min(d, car_sd_seg(p, vec2(1.7, .6), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(4.1, 1.5)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.5), vec2(4.1, 3.0)));
        d = min(d, car_sd_seg(p, vec2(4.1, 3.0), vec2(3.3, 3.8)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.8), vec2(.9, 3.8)));
        return d - r;
    }
    if (g == 7u) { // 7
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(4.2, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.2, 6.4), vec2(1.8, .6)));
        return d - r;
    }
    if (g == 8u) { // 8
        d = min(d, abs(car_sd_box(p, vec2(2.5, 4.95), vec2(1.12, .88)) - .62));
        d = min(d, abs(car_sd_box(p, vec2(2.5, 2.05), vec2(1.22, .96)) - .62));
        return d - r;
    }
    if (g == 9u) { // 9
        d = min(d, car_sd_seg(p, vec2(1.1, 1.3), vec2(1.8, .6)));
        d = min(d, car_sd_seg(p, vec2(1.8, .6), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(4.1, 1.6)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.6), vec2(4.1, 5.5)));
        d = min(d, car_sd_seg(p, vec2(4.1, 5.5), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(.9, 5.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 5.5), vec2(.9, 4.0)));
        d = min(d, car_sd_seg(p, vec2(.9, 4.0), vec2(1.7, 3.2)));
        d = min(d, car_sd_seg(p, vec2(1.7, 3.2), vec2(4.1, 3.2)));
        return d - r;
    }
    uint a = g - 10u; // 0=A .. 25=Z
    if (a == 0u) { // A
        d = min(d, car_sd_seg(p, vec2(.8, .6), vec2(2.5, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.2, .6), vec2(2.5, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.4, 2.4), vec2(3.6, 2.4)));
    } else if (a == 1u) { // B
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(4.0, 5.7)));
        d = min(d, car_sd_seg(p, vec2(4.0, 5.7), vec2(4.0, 4.4)));
        d = min(d, car_sd_seg(p, vec2(4.0, 4.4), vec2(3.3, 3.7)));
        d = min(d, car_sd_seg(p, vec2(1.0, 3.7), vec2(3.3, 3.7)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.7), vec2(4.1, 2.9)));
        d = min(d, car_sd_seg(p, vec2(4.1, 2.9), vec2(4.1, 1.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.4), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(1.0, .6)));
    } else if (a == 2u) { // C
        d = min(d, car_sd_seg(p, vec2(4.1, 5.5), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(.9, 5.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 5.5), vec2(.9, 1.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 1.5), vec2(1.7, .6)));
        d = min(d, car_sd_seg(p, vec2(1.7, .6), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(4.1, 1.5)));
    } else if (a == 3u) { // D
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(3.1, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.1, 6.4), vec2(4.1, 5.3)));
        d = min(d, car_sd_seg(p, vec2(4.1, 5.3), vec2(4.1, 1.7)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.7), vec2(3.1, .6)));
        d = min(d, car_sd_seg(p, vec2(3.1, .6), vec2(1.0, .6)));
    } else if (a == 4u) { // E
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(4.1, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 3.6), vec2(3.5, 3.6)));
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(4.1, .6)));
    } else if (a == 5u) { // F
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(4.1, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 3.6), vec2(3.5, 3.6)));
    } else if (a == 6u) { // G
        d = min(d, car_sd_seg(p, vec2(4.1, 5.5), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(.9, 5.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 5.5), vec2(.9, 1.5)));
        d = min(d, car_sd_seg(p, vec2(.9, 1.5), vec2(1.7, .6)));
        d = min(d, car_sd_seg(p, vec2(1.7, .6), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(4.1, 1.5)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.5), vec2(4.1, 3.2)));
        d = min(d, car_sd_seg(p, vec2(2.6, 3.2), vec2(4.1, 3.2)));
    } else if (a == 7u) { // H
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.0, .6), vec2(4.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 3.6), vec2(4.0, 3.6)));
    } else if (a == 8u) { // I
        d = min(d, car_sd_seg(p, vec2(2.5, .6), vec2(2.5, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.4, 6.4), vec2(3.6, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.4, .6), vec2(3.6, .6)));
    } else if (a == 9u) { // J
        d = min(d, car_sd_seg(p, vec2(3.8, 6.4), vec2(3.8, 1.6)));
        d = min(d, car_sd_seg(p, vec2(3.8, 1.6), vec2(3.0, .6)));
        d = min(d, car_sd_seg(p, vec2(3.0, .6), vec2(1.6, .6)));
        d = min(d, car_sd_seg(p, vec2(1.6, .6), vec2(.9, 1.5)));
    } else if (a == 10u) { // K
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 6.4), vec2(1.2, 3.2)));
        d = min(d, car_sd_seg(p, vec2(2.2, 4.2), vec2(4.2, .6)));
    } else if (a == 11u) { // L
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(1.0, .6)));
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(4.1, .6)));
    } else if (a == 12u) { // M
        d = min(d, car_sd_seg(p, vec2(.8, .6), vec2(.8, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.2, .6), vec2(4.2, 6.4)));
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(2.5, 2.6)));
        d = min(d, car_sd_seg(p, vec2(4.2, 6.4), vec2(2.5, 2.6)));
    } else if (a == 13u) { // N
        d = min(d, car_sd_seg(p, vec2(.9, .6), vec2(.9, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, .6), vec2(4.1, 6.4)));
        d = min(d, car_sd_seg(p, vec2(.9, 6.4), vec2(4.1, .6)));
    } else if (a == 15u) { // P
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(4.1, 5.6)));
        d = min(d, car_sd_seg(p, vec2(4.1, 5.6), vec2(4.1, 4.1)));
        d = min(d, car_sd_seg(p, vec2(4.1, 4.1), vec2(3.3, 3.3)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.3), vec2(1.0, 3.3)));
    } else if (a == 16u) { // Q
        d = min(d, abs(car_sd_box(p, vec2(2.5, 3.6), vec2(1.6, 2.45)) - .42));
        d = min(d, car_sd_seg(p, vec2(2.8, 2.1), vec2(4.3, .5)));
    } else if (a == 17u) { // R
        d = min(d, car_sd_seg(p, vec2(1.0, .6), vec2(1.0, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(3.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 6.4), vec2(4.0, 5.6)));
        d = min(d, car_sd_seg(p, vec2(4.0, 5.6), vec2(4.0, 4.2)));
        d = min(d, car_sd_seg(p, vec2(4.0, 4.2), vec2(3.3, 3.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.4), vec2(1.0, 3.4)));
        d = min(d, car_sd_seg(p, vec2(2.7, 3.4), vec2(4.2, .6)));
    } else if (a == 18u) { // S
        d = min(d, car_sd_seg(p, vec2(4.0, 5.6), vec2(3.2, 6.4)));
        d = min(d, car_sd_seg(p, vec2(3.2, 6.4), vec2(1.7, 6.4)));
        d = min(d, car_sd_seg(p, vec2(1.7, 6.4), vec2(1.0, 5.6)));
        d = min(d, car_sd_seg(p, vec2(1.0, 5.6), vec2(1.0, 4.4)));
        d = min(d, car_sd_seg(p, vec2(1.0, 4.4), vec2(1.7, 3.7)));
        d = min(d, car_sd_seg(p, vec2(1.7, 3.7), vec2(3.3, 3.4)));
        d = min(d, car_sd_seg(p, vec2(3.3, 3.4), vec2(4.1, 2.7)));
        d = min(d, car_sd_seg(p, vec2(4.1, 2.7), vec2(4.1, 1.4)));
        d = min(d, car_sd_seg(p, vec2(4.1, 1.4), vec2(3.3, .6)));
        d = min(d, car_sd_seg(p, vec2(3.3, .6), vec2(1.6, .6)));
        d = min(d, car_sd_seg(p, vec2(1.6, .6), vec2(.9, 1.4)));
    } else if (a == 19u) { // T
        d = min(d, car_sd_seg(p, vec2(.7, 6.4), vec2(4.3, 6.4)));
        d = min(d, car_sd_seg(p, vec2(2.5, .6), vec2(2.5, 6.4)));
    } else if (a == 20u) { // U
        d = min(d, car_sd_seg(p, vec2(1.0, 6.4), vec2(1.0, 1.5)));
        d = min(d, car_sd_seg(p, vec2(1.0, 1.5), vec2(1.8, .6)));
        d = min(d, car_sd_seg(p, vec2(1.8, .6), vec2(3.2, .6)));
        d = min(d, car_sd_seg(p, vec2(3.2, .6), vec2(4.0, 1.5)));
        d = min(d, car_sd_seg(p, vec2(4.0, 1.5), vec2(4.0, 6.4)));
    } else if (a == 21u) { // V
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(2.5, .6)));
        d = min(d, car_sd_seg(p, vec2(4.2, 6.4), vec2(2.5, .6)));
    } else if (a == 22u) { // W
        d = min(d, car_sd_seg(p, vec2(.6, 6.4), vec2(1.5, .6)));
        d = min(d, car_sd_seg(p, vec2(1.5, .6), vec2(2.5, 4.2)));
        d = min(d, car_sd_seg(p, vec2(2.5, 4.2), vec2(3.5, .6)));
        d = min(d, car_sd_seg(p, vec2(3.5, .6), vec2(4.4, 6.4)));
    } else if (a == 23u) { // X
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(4.2, .6)));
        d = min(d, car_sd_seg(p, vec2(.8, .6), vec2(4.2, 6.4)));
    } else if (a == 24u) { // Y
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(2.5, 3.5)));
        d = min(d, car_sd_seg(p, vec2(4.2, 6.4), vec2(2.5, 3.5)));
        d = min(d, car_sd_seg(p, vec2(2.5, 3.5), vec2(2.5, .6)));
    } else if (a == 25u) { // Z
        d = min(d, car_sd_seg(p, vec2(.8, 6.4), vec2(4.2, 6.4)));
        d = min(d, car_sd_seg(p, vec2(4.2, 6.4), vec2(.8, .6)));
        d = min(d, car_sd_seg(p, vec2(.8, .6), vec2(4.2, .6)));
    }
    return d - r;
}
)GLSL" R"GLSL(
// Smooth physical street/sky reflection for vehicle clearcoat and automotive glass (never blocky voxel lookups).
vec3 car_env(vec3 p, vec3 r, float open_, vec3 bounce_off, float rough) {
    float wet = F.wet.y;
    float night = F.hour.x;
    float g_sky = grey();
    // Soft sliding sky reflection with subtle coastal cloud gradient
    vec3 sky_c = heavens(vec3(r.x, max(r.y, .02), r.z));
    float cl = noise(r.xz / (max(r.y, .06) + .24) * 1.45 + vec2(3.7, 1.9));
    float cl2 = noise(r.xz / (max(r.y, .08) + .38) * 3.1 + vec2(9.2, 5.4));
    float cloud = smoothstep(.28, .82, cl * .68 + cl2 * .32);
    vec3 cloud_tint = mix(vec3(.88, .91, .95), vec3(.62, .65, .69), g_sky);
    cloud_tint = mix(cloud_tint, vec3(.85, .52, .34), F.hour.y * (1. - .7 * g_sky));
    cloud_tint = mix(cloud_tint,sky_c*1.13,F.disc.w);
    sky_c = mix(sky_c, mix(sky_c, cloud_tint, .38 * (1. - night)), cloud * smoothstep(.02, .30, r.y));
    // Soft horizon glow and dusk gradient
    float hor = exp(-abs(r.y) * 7.5);
    sky_c += vec3(.22, .24, .27) * hor * (1. - night) * (.4 + .4 * g_sky);
    // Soft buildings / street-wall reflection band tinted by actual local GI bounce
    float roof_h = .06 + .16 * (1. - open_) + .045 * noise(r.xz * 2.6 + p.xz * .00025);
    vec3 wall_base = mix(vec3(.075, .068, .062), vec3(.010, .011, .015), night);
    vec3 wall_c = mix(wall_base, max(bounce_off * .62, wall_base * .6), .65);
    float win_band = smoothstep(.02, .12, r.y) * (1. - smoothstep(roof_h - .05, roof_h, r.y));
    wall_c += vec3(.045, .048, .052) * (1. - night) * win_band * (.5 + .5 * noise(r.xz * 9.0 + 1.3));
    if (house_light() > .05) wall_c += vec3(.55, .36, .14) * house_light() * win_band * smoothstep(.58, .85, noise(r.xz * 7.5 + 4.1)) * .45;
    // Darker street/tarmac reflection below the horizon line
    vec3 road_base = mix(vec3(.085, .087, .090), vec3(.009, .010, .014), night);
    road_base *= mix(1., .68, wet);
    vec3 road_c = mix(road_base, max(bounce_off * .42, road_base * .5), .55);
    float blur = mix(.028, .22, clamp(rough, 0., 1.));
    vec3 below = mix(road_c, wall_c, smoothstep(-.16 - blur, .02 + blur, r.y));
    vec3 env = mix(below, sky_c, smoothstep(roof_h - blur, roof_h + blur * 1.4, r.y));
    return env;
}

// Clearcoat environment + crisp top-surface Fresnel highlight for vehicles inside light().
vec3 car_coat_env(vec3 p, vec3 rel, vec3 flat_n, vec3 n, vec3 r, vec3 v, float open_, vec3 bounce_off, float rough, float mirror_mag, float damp, inout vec3 c, vec3 warm, float sh, float ndl, vec3 shine) {
    float up_face = smoothstep(.35, .86, n.y);
    float c_rough = mix(rough, max(.045, rough * .62), up_face);
    c_rough = mix(c_rough, max(.035, c_rough * .60), damp * .65);
    vec3 env = car_env(p, r, open_, bounce_off, c_rough);
    if (F.field.w > 0. && length(rel) < 55000. && c_rough < .45) {
        vec4 g = glimpsed(rel, flat_n, r, max(c_rough, .08));
        float g_w = g.a * .34 * (1. - smoothstep(.16, .45, c_rough)) * (1. - smoothstep(18000., 45000., length(rel)));
        env = mix(env, g.rgb, g_w);
    }
    // Crisp clearcoat layer Fresnel: stronger on smooth roofs/bonnets, soft horizon sweep on flanks, fading on chalky/primer panels
    float ndv = clamp(dot(v, n), 0., 1.);
    float fr = pow(1. - ndv, 4.0);
    float coat_w = (1. - smoothstep(.24, .66, c_rough)) * clamp(mirror_mag * .52, 0., 1.25);
    float f0_c = mix(.065, .125, up_face);
    float fres = f0_c + (1. - f0_c) * fr;
    // Direct clearcoat sky/street reflection layer (stronger & sharper on roof and bonnet, slicker in rain)
    float cc_str = mix(.16, .42, up_face) * (1. + .28 * damp) * coat_w * mix(1., .16, c_rough);
    c += env * fres * cc_str;
    // Add crisp wet/clearcoat direct sun glint on roofs and curved shoulders
    vec3 h = normalize(v + F.sun.xyz);
    float ndh = max(dot(n, h), 0.);
    float exp_c = mix(240., 1600., (1. - c_rough) * (.45 + .55 * up_face));
    c += warm * sh * max(ndl, 0.) * (1. - grey() * .92) * coat_w * fres * pow(ndh, exp_c) * mix(2.0, 14.0, 1. - c_rough);
    c += shine * coat_w * (.40 + 1.6 * fres);
    return env * (1. + .75 * up_face * coat_w) * mix(.90, 1.45, fres);
}

// Aged 1980s/90s car paint, clearcoat aging, 1-in-20 mismatched/primer panel, lower 40 cm & wheel-arch road dust.
void car_paint_finish(vec3 rel, uint top, inout Surf s) {
    float wet = F.wet.y;
    float dirt = 1. - float(top & 15u) / 15.;
    uint top_byte = v_tint >> 24;
    bool is_fleet_livery = v_room.y < 0. && v_room.y >= -5. && top_byte >= 128u && top_byte <= 176u;
    bool is_ordinary = (v_room.y == -6. || v_room.y == -1.) && !is_fleet_livery;

    // 1. Subtle 1980s/90s colour toning (slightly less toy-neon saturation on solid paints)
    float luma = dot(s.c, vec3(.299, .587, .114));
    float sat_trim = is_ordinary ? .09 : .04;
    s.c = mix(s.c, vec3(luma), sat_trim);

    // 2. Aging state per vehicle: ~12% very clean waxed, ~15% sun-faded chalky, rest normal lived-in
    float age_r = rnd(v_seed + 31u);
    float very_clean = is_ordinary ? step(.88, age_r) : 0.;
    float faded = is_ordinary ? smoothstep(.18, .02, age_r) : 0.;
    float up_sun = smoothstep(.25, .82, s.n.y);
    float ox_noise = noise(v_tex.xz * .0085 + float(v_seed % 113u) * 3.1);
    float fade_amt = faded * (.30 + .70 * up_sun) * (.68 + .50 * ox_noise);
    if (fade_amt > .01) {
        vec3 chalk = mix(vec3(luma * 1.18 + .06), s.c * 1.12 + vec3(.055, .052, .048), .55);
        s.c = mix(s.c, chalk, clamp(fade_amt * .44, 0., .48));
        s.rough = mix(s.rough, .46, clamp(fade_amt * .85, 0., .88));
        s.mirror *= mix(1., .42, clamp(fade_amt * .8, 0., .8));
    }
    if (very_clean > .5) {
        s.rough = .065;
        s.mirror = -2.45;
        dirt *= .22;
    } else {
        s.rough = mix(s.rough, .13 + .05 * rnd(v_seed + 37u), (1. - faded) * .6);
        s.mirror = mix(s.mirror, -2.15, (1. - faded) * .5);
    }

    // 3. One in twenty ordinary cars/small vans with one body panel in another red or primer (exact shut-line panel ID in v_uv.x)
    int pid = int(floor(v_uv.x + .5));
    if (is_ordinary && pid >= 1 && pid <= 5 && (hash(v_seed + 77u) % 20u) == 0u) {
        uint which = 1u + (hash(v_seed + 79u) % 5u);
        if (pid == int(which)) {
            uint pkind = hash(v_seed + 83u) % 3u;
            vec3 base_t = rgb8(v_tint);
            bool already_red = base_t.r > max(base_t.g, base_t.b) * 1.75 && base_t.r > .10;
            float mott = .92 + .16 * noise(v_tex.zy * .03 + v_tex.x * .02);
            if (pkind == 0u) {        // matte red-oxide primer
                s.c = vec3(.23, .052, .038) * mott;
                s.rough = .84;
                s.mirror = -.14;
            } else if (pkind == 1u) { // matte light-grey primer
                s.c = vec3(.28, .29, .30) * mott;
                s.rough = .85;
                s.mirror = -.12;
            } else {                  // mismatched donor red panel (contrasting shade if body already red)
                s.c = (already_red ? (base_t.r > .24 ? vec3(.14, .014, .018) : vec3(.46, .035, .022)) : vec3(.40, .028, .022)) * (.94 + .12 * mott);
                s.rough = .22;
                s.mirror = -1.55;
            }
        }
    }

    // 4. Road dust on the lower 40 cm (174 city units) and round the wheel arches
    float y_m = v_tex.y / 434.0;
    float low40 = smoothstep(.46, .11, y_m);
    float axle_z = v_room.y == -4. ? 1110. : (v_room.y == -3. || v_room.y == -7.) ? 790. : v_room.y == -2. ? 650. : 548.;
    float dz_front = v_tex.z - axle_z;
    float dz_rear = v_tex.z + axle_z;
    // Concentrated spray around arches, trailing further aft behind each wheel
    float arch_f = exp(-pow((dz_front + 70.) / 210., 2.)) * smoothstep(.58, .12, y_m);
    float arch_r = exp(-pow((dz_rear + 80.) / 230., 2.)) * smoothstep(.62, .12, y_m);
    float arch_spray = max(arch_f, arch_r) * smoothstep(.18, .58, abs(s.n.x) + abs(s.n.z) * .55);
    float mottle = .58 + .42 * noise(v_tex.zy * .038 + v_tex.x * .022 + float(v_seed % 97u));
    float speck = .72 + .28 * noise(v_tex.zy * .19 + v_tex.x * .15);
    float dust_lvl = mix(.42, .96, dirt) * (1. - .76 * very_clean) * (1. + .35 * wet);
    float grime = clamp((low40 * .78 + arch_spray * .96) * mottle * speck * dust_lvl, 0., .84);
    vec3 dust_col = mix(vec3(.19, .175, .150), vec3(.046, .042, .036), wet * .88);
    s.c = mix(s.c, dust_col, grime * .66);
    s.rough = mix(s.rough, mix(.82, .32, wet), clamp(grime * 1.18, 0., .94));
    s.mirror *= 1. - grime * mix(.80, .28, wet);

    // Subtle clearcoat micro-orange-peel only very close (1.5-4m)
    float close_k = 1. - smoothstep(1000., 2600., length(rel));
    if (close_k > .01 && s.rough < .30) {
        vec2 op = vec2(noise(v_tex.xz * .85 + v_tex.y * .5), noise(v_tex.zy * .85 + v_tex.x * .5 + 7.3)) - .5;
        s.n = normalize(s.n + vec3(op.x, op.y * .5, op.y) * .014 * close_k);
    }
}

// Under-car dense dark contact shadow + realistic dark reflective automotive glass + sun strips.
vec4 car_pane_finish(vec3 rel, vec3 n, float white, bool cover) {
    if (v_uv.y > 3.) {
        float a = v_uv.y - 4.;
        if (v_uv.x < .05) {
            // Dense dark shadow directly under body & tyres, smooth soft feathered edge
            float t = clamp(a / .66, 0., 1.);
            float edge = t * t * (3. - 2. * t);
            float core = smoothstep(.24, .88, t);
            float dense = mix(edge * .62, .93, core);
            // Slightly softer peak under overcast/rain/night while staying grounded
            float peak = mix(.93, .82, grey() * .55 + F.hour.x * .35);
            return vec4(0., 0., 0., clamp(dense * (peak / .93), 0., .94));
        }
        vec3 none, p = F.cam.xyz + rel + n * 200.;
        vec3 lit = heavens(vec3(0., 1., 0.)) * (.35 + .65 * openness(p)) + vec3(1., .93, .82) * F.sun.w * .55 * max(F.sun.y, 0.) + lamps_at(p, n, -normalize(rel), .6, none);
        return vec4(lit * v_uv.x * a, a);
    }
    vec3 v = normalize(rel), r = reflect(v, n);
    float ndv = clamp(dot(-v, n), 0., 1.);
    float f = .085 + .915 * pow(1. - ndv, 3.8);
    vec3 at = F.cam.xyz + rel;
    float open_ = open_to(at, n, 1700.);
    vec3 bounce_off = vec3(.14, .13, .12) * (1. - .85 * F.hour.x);
    if (F.field.w > 0. && !(abroad(at) && housed(at))) {
        float th, se;
        bounced(at, n, normalize(mix(r, n, .35)), th, se, bounce_off);
    }
    vec3 env = abroad(at) && housed(at) ? hall(at, r) : car_env(at, r, open_, bounce_off, cover ? .04 : .03);
    float near_ = 1. - smoothstep(14000., 28000., length(rel));
    if (F.field.w > 0. && near_ > 0. && !(abroad(at) && housed(at))) {
        vec4 g = glimpsed(rel, n, r, .08);
        env = mix(env, g.rgb, g.a * .28 * near_);
    }
    float up_g = smoothstep(.22, .72, n.y);
    vec3 c = env * min(f * (1.52 + .42 * up_g), 1.);
    float sun = pow(max(dot(r, F.sun.xyz), 0.), 2200.) * F.sun.w * (1. - grey());
    if (sun > .01) c += mix(vec3(1., .91, .74),F.disc.rgb,F.disc.w) * sun * 3.2 * sunlight(rel, n);
    vec3 shine;
    lamps_at(at, n, -v, .08, shine);
    vec3 day = heavens(vec3(0., 1., 0.));
    c = mix(c, mix(day, vec3(dot(day, vec3(.3, .5, .2))), .8) * (.6 + .6 * open_to(at, n, 400.)), white);
    if (cover) return vec4(c * .48 + shine * .16, f * .58 + .04);

    // Dark tinted automotive glass: dark green-charcoal base so interior seats/steering show cleanly behind
    bool cabin_lit = (uint(v_room.x + .5) & 64u) != 0u;
    float base_a = cabin_lit ? .26 : mix(.48, .39, smoothstep(.35, .75, abs(n.y)));
    vec3 tint_c = vec3(.009, .016, .015) * (1. - .75 * F.hour.x);

    // Graduated top windscreen sun strip on ~38% of passenger cars and small vans (both parked & moving)
    bool is_car = (v_room.y == -6. || v_room.y == -1.) && v_tex.y < 760.;
    bool has_ws_uv = v_uv.y > .02 && v_uv.y < 1.5;
    bool is_ws = is_car && v_tex.z > 60. && (has_ws_uv || (v_kind == 1u && v_n.z > .30 && abs(v_n.x) < .45));
    float strip_k = 0.;
    if (is_ws && rnd(v_seed + 53u) < .38) {
        // Use explicit windscreen V in v_uv.y if present (>0.02), else fall back to model height
        float top_band = has_ws_uv ? smoothstep(.71, .82, v_uv.y) : smoothstep(520., 560., v_tex.y);
        if (top_band > .005) {
            uint stype = hash(v_seed + 59u) % 3u;
            vec3 strip_col = stype == 0u ? vec3(.006, .058, .145) : (stype == 1u ? vec3(.006, .064, .038) : vec3(.008, .010, .013));
            strip_col *= (1. - .92 * F.hour.x) * (1. - .38 * grey());
            base_a = mix(base_a, .97, top_band);
            tint_c = mix(tint_c, strip_col, top_band);
            strip_k = top_band;
        }
    }
    float alpha = mix(f + (1. - f) * base_a, 1., white * .85);
    vec3 out_c = c * mix(1., .64, strip_k) + tint_c * (1. - f * mix(1., .55, strip_k)) * base_a + shine * .18;
    return vec4(out_c, alpha);
}
)GLSL" R"GLSL(
// Fluted headlamps and jewel ruby/amber/white tail lenses with parallax depth.
void car_lens_finish(uint code, uint on, inout Surf s) {
    float left = step(0., v_tex.x), t = F.cam.w, e = 0.;
    vec3 c = vec3(.66, .68, .70);
    if (code == 1u) c = vec3(.44, .007, .009);
    if (code == 2u) c = vec3(.84, .21, .008);
    if (code == 3u) c = vec3(.58, .59, .57);
    if (code == 4u) c = vec3(.02, .07, .55);

    vec2 q = vec2((v_uv.x - float(code)) * 2.5, v_uv.y * 2. - 1.);
    vec3 lv = to_local(normalize(-v_rel));
    vec2 para = lv.xy * (code == 0u ? .14 : .09);
    vec2 qp = q - para;
    float near_ = smoothstep(.55, .10, fwidth(q.x) * 7.);
    float r = length(qp * vec2(1., .88));
    float bulb = exp(-2.4 * r * r);
    float border = smoothstep(1.02, .85, max(abs(q.x), abs(q.y)));

    if (code == 0u) {
        // Fluted glass headlamp over recessed silver parabolic bowl (no black dot artifact!)
        float flute_x = sin(q.x * 34.0);
        float flute_y = sin(q.y * 14.0);
        float rib = (flute_x * .72 + flute_y * .28) * near_;
        float prism_l = .5 + .5 * flute_x;
        float joint = smoothstep(.045, .015, abs(abs(q.y) - .38));
        // Parabolic bowl reflection: sky below, dark road above, bright centre diffuser ring
        float bowl_sky = smoothstep(.34, -.26, qp.y + (prism_l - .5) * .20 * near_ - .18 * abs(qp.x));
        vec3 bowl = mix(vec3(.14, .15, .17), vec3(.88, .91, .94), bowl_sky);
        bowl *= mix(1., .76 + .36 * prism_l, near_) * (1. - .24 * joint * near_);
        // Subtle metallic bulb diffuser cap in centre (bright silver ring, warm grey cap)
        float cap_ring = smoothstep(.26, .18, r) - smoothstep(.15, .10, r);
        bowl = mix(bowl, vec3(.92, .92, .90), cap_ring * .65);
        bowl = mix(bowl, vec3(.42, .43, .45), smoothstep(.13, .08, r) * .55);
        s.c = bowl * mix(.22, 1., border);
        s.n = normalize(s.n + vec3(rib * .26, flute_y * .08 * near_, 0.));
        s.metal = .28; s.rough = .09; s.mirror = -1.65; s.ao = 1.;
        if ((on & 1u) != 0u) e = (10.5 * bulb * (.78 + .44 * prism_l) + 1.4) * border;
        c = vec3(1., .88, .64);
    } else {
        // Multi-cell jewel optics (ruby red / amber / reversing) with sleek horizontal prism ribs & internal depth
        float ry = sin(q.y * 36.0);
        float rx = sin(q.x * 46.0);
        float cell_div = smoothstep(.048, .014, abs(q.y));
        float rib_h = .5 + .5 * ry;
        float micro_v = .5 + .5 * rx;
        float inner_ref = (.34 + .92 * bulb) * mix(1., .80 + .26 * rib_h + .09 * micro_v, near_);
        // Subtle bright internal specular sparkle along prism flutes
        float facet_glint = pow(max(0., rib_h * .8 + micro_v * .2), 4.) * bulb * near_ * .32;
        vec3 jewel = c * inner_ref + (c * 1.35 + vec3(.06)) * facet_glint;
        jewel *= mix(.26, 1., border) * (1. - .34 * cell_div * near_);
        s.c = jewel;
        s.n = normalize(s.n + vec3(rx * .07, ry * .22, 0.) * near_);
        s.metal = .10; s.rough = .07; s.mirror = -1.70; s.ao = 1.;
        if (code == 1u) e = (((on & 2u) != 0u && v_uv.y > .5 ? 5.5 : 0.) + ((on & 1u) != 0u ? 1.35 : 0.)) * (.45 + 1.15 * bulb) * border;
        if (code == 2u && (on & (left > .5 ? 4u : 8u)) != 0u) e = 4.5 * step(.5, fract(t * 1.45)) * (.5 + .9 * bulb) * border;
        if (code == 3u && (on & 16u) != 0u) e = 3.2 * (.5 + .8 * bulb) * border;
        if (code == 4u && (on & 32u) != 0u) e = 9.5 * step(.72, fract(t * 2.1 + left * .5)) * border;
    }
    if (code < 2u) e *= mix(code == 0u ? .18 : .45, 1., pow(max(dot(normalize(-v_rel), to_world(vec3(0., 0., code == 0u ? 1. : -1.))), 0.), 2.4));
    s.emit = c * (e + .025 * (1. - F.hour.x) * border);
}

// Crisp UK acrylic number plate with SDF letters, thin dark edge rim, mounting screw caps, road dust.
bool car_plate_sdf(int code, int age, inout Surf s) {
    if (code < 0 || code > 2) return false;
    const int USED_L[20] = int[20](1,2,3,4,5,6,7,9,10,11,12,13,15,17,18,19,20,21,23,24);
    const int YEAR_L[15] = int[15](0,1,2,3,4,5,6,7,9,10,11,12,13,15,17);
    vec2 uv = vec2(v_uv.x - 2. * float(age), fract(v_uv.y));
    float long_w = code == 2 ? 25. : 47.;
    float tall_h = code == 2 ? 18.6 : 10.;
    vec2 q = uv * vec2(long_w, tall_h) - vec2(1.5);

    int from = 0;
    vec2 cq = q;
    if (code == 2) {
        if (cq.y < 9.) { from = 4; cq.x -= 3.; } else cq.y -= 10.;
    } else if (cq.x > 26.5) {
        from = 4; cq.x -= 27.;
    }
    int k = int(floor(cq.x / 6.));
    float ink_t = 0.;
    if (cq.x >= -.4 && k >= 0 && k <= (from == 0 ? 3 : 2) && cq.y >= -.4 && cq.y <= 7.4) {
        vec2 lp = vec2(cq.x - 6. * float(k), cq.y);
        int idx = k + from;
        float r = rnd(v_seed + uint(idx) * 7919u);
        uint g;
        if (idx == 0) g = uint(10 + YEAR_L[clamp(age * 5 + int(r * 5.), 0, F.year.z > .5 ? 14 : 13)]);
        else if (idx == 1) g = 1u + uint(r * 8.999);
        else if (idx == 5 + int(v_seed & 1u)) g = (v_seed & 2u) == 0u ? 18u : 35u;
        else g = idx < 4 ? uint(r * 9.99) : uint(10 + USED_L[int(r * 19.99)]);
        float d = car_sdf_glyph(g, lp);
        float w = clamp(fwidth(q.x) * .65, .04, .35);
        ink_t = 1. - smoothstep(-w, w, d);
    }

    // Authentic reflective UK white (front) and yellow (rear) acrylic plate colours
    vec3 back = code == 0 ? vec3(.76, .76, .74) : vec3(.78, .53, .032);
    vec3 ink = vec3(.011, .012, .014);
    // Subtle acrylic edge shadow / hairline border
    vec2 edge = min(uv, 1. - uv);
    float rim = 1. - smoothstep(.012, .030, min(edge.x * (code == 2 ? 1.4 : 4.2), edge.y));
    back *= mix(1., .68, rim);
    vec3 col = mix(back, ink, ink_t);

    // Two tiny plastic screw caps (clear of text, near outer margins)
    float s1 = length((uv - vec2(.045, .5)) * vec2(code == 2 ? 1.4 : 4.6, 1.));
    float s2 = length((uv - vec2(.955, .5)) * vec2(code == 2 ? 1.4 : 4.6, 1.));
    float screw = 1. - smoothstep(.055, .085, min(s1, s2));
    vec3 cap_col = (hash(v_seed + 91u) & 1u) != 0u ? back * .86 : vec3(.02, .02, .022);
    col = mix(col, cap_col, screw * .85);

    // Slight road grime on dirty vehicles
    float dirt = 1. - float((v_tint >> 24) & 15u) / 15.;
    float dust = dirt * smoothstep(.65, .0, uv.y) * (.45 + .55 * noise(uv * vec2(12., 4.) + float(v_seed % 53u)));
    col = mix(col, mix(vec3(.18, .16, .14), vec3(.05, .046, .04), F.wet.y), dust * .42);

    s.c = col;
    s.rough = mix(.18, .55, dust * .6);
    s.mirror = -.45 * (1. - dust * .5);
    return true;
}

// Vehicle trim refinement: persistent 4 mm shut lines, matte black pebble bumpers, dusty tyres, realistic rims.
void car_trim_finish(vec3 rel, vec3 tint, inout Surf s) {
    float d = length(rel);
    float wet = F.wet.y;
    // 1. Shut lines: stay deep dark up to 18 m, fading gently only far down the street
    if (v_uv.y >= 3.) {
        s.c = mix(vec3(.009, .010, .012), tint * .32, smoothstep(7800., 16500., d));
        s.rough = .88;
        return;
    }
    bool seat = v_uv.y >= 2. && v_uv.y < 3.;
    if (seat || s.metal > .4) return;
    float mx = max(s.c.r, max(s.c.g, s.c.b));
    float mn = min(s.c.r, min(s.c.g, s.c.b));
    bool neutral = (mx - mn) < .018;
    // 2. Matte black bumpers, side rub strips, mirrors, handles (BLACK: rough ~0.55)
    if (neutral && mx > .003 && mx < .045 && s.rough > .42 && s.rough < .72) {
        float close_k = 1. - smoothstep(1400., 4800., d);
        float uv_fade = rnd(v_seed + 61u) * .014;
        float grain = noise(v_tex.xy * 1.45 + v_tex.z * 1.15) - .5;
        s.c = vec3(.018 + uv_fade, .019 + uv_fade, .021 + uv_fade) * (1. + .16 * grain * close_k);
        if (close_k > .01) {
            float gx = noise(v_tex.xz * 2.4 + v_tex.y * 1.8) - .5;
            float gy = noise(v_tex.zy * 2.4 + v_tex.x * 1.8 + 5.1) - .5;
            s.n = normalize(s.n + vec3(gx, gy, gx * .5) * .065 * close_k);
        }
        // Lower road dust along bottom of bumpers/sills
        float low = smoothstep(155., 55., v_tex.y) * (.35 + .65 * (1. - float((v_tint >> 24) & 15u) / 15.));
        s.c = mix(s.c, mix(vec3(.14, .13, .115), vec3(.038, .035, .032), wet), low * .45);
        s.rough = mix(.66, .28, wet);
        return;
    }
    // 3. Tyres (TYRE / RUBBER: rough >= 0.72, low height)
    if (neutral && mx < .055 && s.rough >= .72 && v_tex.y < 380.) {
        float low_t = v_kind == 4u ? smoothstep(.75, .15, abs(s.n.x)) * .40 : smoothstep(75., 18., v_tex.y) * .42 + smoothstep(.65, .20, abs(s.n.x)) * .22;
        float grain = .90 + .20 * noise(v_tex.yz * .75 + v_tex.x * .5);
        s.c = mix(vec3(.016, .016, .017), mix(vec3(.095, .088, .078), vec3(.024, .022, .020), wet), clamp(low_t, 0., .55)) * grain;
        s.rough = mix(.88, .38, wet);
        return;
    }
    // 4. Wheel rims / hub caps: tone down overly bright plastic-white rims and add subtle hub brake dust
    if (neutral && mx > .18 && s.rough >= .22 && s.rough <= .46 && v_tex.y < 320. && (abs(v_tex.x) > 210. || v_kind == 4u)) {
        float dust = .14 + .24 * (1. - float((v_tint >> 24) & 15u) / 15.);
        s.c = min(s.c, vec3(.40, .41, .42)) * (1. - dust * .45);
        s.metal = max(s.metal, .35);
        s.rough = mix(s.rough, .42, dust);
    }
}
)GLSL"
