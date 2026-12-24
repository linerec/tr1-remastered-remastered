// Snow that fell with the weather (weather.h, Lara's Home): what walks or drives over it presses its shape into the
// snow map, as Lara does in deep snow. The townsfolk leave prints, every vehicle four tyre tracks, Lara her steps;
// while it goes on snowing the marks fill in again. Game thread, after snow_post. The cover itself is drawn by
// home_snow.inl, which reads the same map.
struct Walker { float x, z, yaw; };
int scan_walkers(Walker* out, int max_n, float cx, float cz, float reach) {
    int n = 0;
    __try {
        uint8_t* rooms = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ROOMS_PTR);
        uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        const int nrooms = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
        const uint8_t* lara = tr1::lara_item();
        if (!rooms || !items || nrooms <= 0) return 0;
        for (int r = 0; r < nrooms && r < 1024 && n < max_n; ++r) {
            int guard = 0;
            for (int16_t idx = *reinterpret_cast<int16_t*>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE + tr1::ROOM_ITEM_LIST);
                 idx >= 0 && guard < 512 && n < max_n; ++guard) {
                const int item = idx;
                const uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
                idx = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_NEXT_ITEM);
                const uint16_t flags = *reinterpret_cast<const uint16_t*>(it + tr1::ITEM_FLAGS);
                if (it == lara || (flags & tr1::ITEM_STATUS_MASK) == tr1::ITEM_STATUS_MASK) continue;
                const float x = static_cast<float>(*reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X));
                const float z = static_cast<float>(*reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Z));
                if (fabsf(x - cx) > reach || fabsf(z - cz) > reach || !quest_npc_item(item)) continue;
                out[n++] = {x, z, *reinterpret_cast<const uint16_t*>(it + tr1::ITEM_ROT_Y) * (6.2831853f / 65536.0f)};
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return n;
}

// One contact patch at (x, z), lying along (fx, fz). Under g_def_mx.
void track_patch(float x, float z, float fx, float fz, float hl, float hw, float press) {
    each_texel(x, z, hypotf(hl, hw) + 44.0f, [&](uint8_t* t, float wx, float wz) {
        const float dx = wx - x, dz = wz - z;
        const snowtracks::Mark m = snowtracks::patch(dx * fx + dz * fz, dx * fz - dz * fx, hl, hw);
        if (m.press > 0.0f || m.rim > 0.02f) put(t, press * m.press, 0.35f * m.rim, 0, 0);
    });
}

void snow_weather_post() {
    static unsigned ticks = 0;
    static float fill = 0.0f;
    static Walker walkers[96];
    const float cover = weather::snow_cover();
    if (cover <= 0.03f || !rock_mod.on || !g_base) return;
    const int level = level_number_now();
    if (level != 0) return;
    const LaraNow l = lara_now();
    if (!l.ok) return;
    const float half = kDefN * kDefCell / 2;
    std::lock_guard<std::mutex> lock(g_def_mx);
    if (level != g_def_level) {
        g_def_level = level;
        g_steps.clear();
        g_def_ox = INT_MIN;
    }
    if (g_def_ox == INT_MIN || fabsf(l.x - (g_def_ox + half)) > half * 0.5f || fabsf(l.z - (g_def_oz + half)) > half * 0.5f)
        def_recentre(static_cast<float>(l.x), static_cast<float>(l.z));
    if (g_def.empty()) return;
    const float mx = g_def_ox + half, mz = g_def_oz + half;
    ++ticks;
    // vehicles: 2- or 4-wheel grounded tyres, deduplicating any boarded vehicle item_idx
    const bool others = weather::tracks();   // (the Lara's Home panel)
    const auto fleet = weather::channel().read();
    bool saw_boarded = false;
    for (int i = 0; i < fleet.count && others; ++i) {
        const auto& c = fleet.car[i];
        if (fleet.boarded_item >= 0 && c.item_idx == fleet.boarded_item) {
            if (saw_boarded) continue;
            saw_boarded = true;
        }
        if (fabsf(c.x - mx) > half + 900.0f || fabsf(c.z - mz) > half + 900.0f) continue;
        if (c.wheel_count == 2) {
            for (int w = 0; w < 2; ++w) {
                if (!((c.grounded_mask >> w) & 1u)) continue;
                const float sgn = (w == 0) ? 0.34f : -0.34f;
                const float wx = c.x + c.dx * (c.length * sgn);
                const float wz = c.z + c.dz * (c.length * sgn);
                track_patch(wx, wz, c.dx, c.dz, 56.0f, 18.0f, 0.90f);
            }
        } else {
            for (int w = 0; w < 4; ++w) {
                if (!((c.grounded_mask >> w) & 1u)) continue;
                float wx, wz;
                snowtracks::wheel(w, c.x, c.z, c.dx, c.dz, c.halfTrack, c.length, wx, wz);
                track_patch(wx, wz, c.dx, c.dz, 74.0f, c.halfTrack > 350.0f ? 40.0f : 30.0f, 0.95f);
            }
        }
    }
    // the townsfolk: a print about every third of a second, left and right in turn
    const int n = others ? scan_walkers(walkers, 96, mx, mz, half) : 0;
    for (int i = 0; i < n; ++i) {
        if ((ticks + static_cast<unsigned>(i) * 3u) % 10u) continue;
        const Walker& w = walkers[i];
        const float fx = sinf(w.yaw), fz = cosf(w.yaw);
        float px, pz;
        snowtracks::foot(static_cast<int>((ticks + static_cast<unsigned>(i) * 3u) / 10u), w.x, w.z, fx, fz, px, pz);
        track_patch(px, pz, fx, fz, 27.0f, 10.0f, 0.85f);
    }
    // the people of a film that plays here
    for (filmplay::Print p; filmplay::take_print(p);) track_patch(p.x, p.z, sinf(p.yaw), cosf(p.yaw), p.along, p.across, p.deep);
    // Lara on foot only: suppress walking footprints while mounted in any vehicle!
    if (!bike_riding() && !l.air && ticks % 6u == 0 && !g_wsnow_marks.load()) {
        const float yaw = l.yaw * (6.2831853f / 65536.0f), fx = sinf(yaw), fz = cosf(yaw);
        float px, pz;
        snowtracks::foot(static_cast<int>(ticks / 6u), static_cast<float>(l.x), static_cast<float>(l.z), fx, fz, px, pz);
        track_patch(px, pz, fx, fz, 28.0f, 11.0f, 0.9f);
    }
    // it goes on snowing: the marks fill in again, in about a minute of full snowfall
    fill += weather::snow() * 255.0f / (60.0f * 30.0f);
    const int step = static_cast<int>(fill);
    if (step <= 0) return;
    fill -= static_cast<float>(step);
    for (int t = 0; t < kTiles * kTiles; ++t) {
        if (!g_tile_live[t]) continue;
        const int x0 = (t % kTiles) * kTile, z0 = (t / kTiles) * kTile;
        bool any = false;
        for (int z = z0; z < z0 + kTile; ++z) {
            uint8_t* p = &g_def[(static_cast<size_t>(z) * kDefN + x0) * 4];
            for (int x = 0; x < kTile; ++x, p += 4) {
                if (!(p[0] | p[1])) continue;
                p[0] = p[0] > step ? static_cast<uint8_t>(p[0] - step) : 0;
                p[1] = p[1] > step ? static_cast<uint8_t>(p[1] - step) : 0;
                any = true;
            }
        }
        def_touch(t);
        if (!any) g_tile_live[t] = 0;
    }
}
