// The country south of the city (blocks z < 0 of the plan) for the ear: larks, hedges, sheep, brook, bell and the sea behind the
// hill. Part of city_sound.cpp, inside its unnamed namespace. The ground is DATA\GYM.LND (country_floor.h), copied by land();
// what stands where follows from what lies there, only the houses and the flocks are named (laras_home/shire/plan.py).
constexpr float kWest = 180, kNorth = 488;              // the plan's corner in the level, blocks
float plan_x(float level) { return (level + kWest) * kBlock; }
float plan_z(float level) { return (level - kNorth) * kBlock; }

enum Spot : uint8_t { S_lark, S_hedge, S_wood, S_rooks, S_sheep, S_cows, S_yard, S_swallows, S_tower, S_brook, S_weir, S_mill, S_shore, S_light, S_post, S_barn, S_blossom, S_fox,
                      S_field, S_downs, S_gulls, Spots };
struct Place { float p[3]; uint8_t what, more; uint32_t seed; float next = 0, level = 0; };

struct Country {
    bool on = false;
    int x0 = 0, z0 = 0, nx = 0, nz = 0;                 // samples, two a block
    std::vector<uint8_t> kind;
    std::vector<int16_t> high;                          // a block apart, units over the street
    int hx = 0, hz = 0;
    enum Near { Leaves, Hedges, Corn, Meadow, Nears };
    int cx = 0, cz = 0;                                 // cells of two blocks
    std::vector<float> near_[Nears];
    std::vector<Place> place;
    float now[8] = {}, dir[8][2] = {};
    float shelter = 0, wood = 0;
    std::vector<Animal> beast;
    float hush = -99;                                   // until when nobody sings: there was a shot
    float beasts_at = -99, scare = 0, plane_at = 0, plane_in = 90, away = 0;
    float plane[3] = {}, plane_v[3] = {};
    struct { uint32_t id = 0; float next = 0; } voice[256];
} land_;
constexpr int kCell = 2;
constexpr float kSurf = 8;                              // blocks from the water's edge to the breakers one hears from afar

int land_kind(float x, float z) {                       // country::Kind, -1 outside
    if (!land_.on) return -1;
    const int i = int(std::floor((x / kBlock - kWest - land_.x0) * 2 + .5f)), j = int(std::floor((z / kBlock + kNorth - land_.z0) * 2 + .5f));
    return i < 0 || j < 0 || i >= land_.nx || j >= land_.nz ? -1 : land_.kind[size_t(i) * land_.nz + j];
}
float land_high(float x, float z) {
    if (!land_.on) return 0;
    const float u = (std::min)((std::max)(x / kBlock - kWest - land_.x0, 0.f), land_.hx - 1.001f), v = (std::min)((std::max)(z / kBlock + kNorth - land_.z0, 0.f), land_.hz - 1.001f);
    const int i = int(u), j = int(v);
    const float a = u - i, b = v - j;
    const int16_t* p = &land_.high[size_t(i) * land_.hz + j];
    return (p[0] * (1 - a) + p[land_.hz] * a) * (1 - b) + (p[1] * (1 - a) + p[land_.hz + 1] * a) * b;
}
float land_near(int k, float x, float z) {
    const auto& a = land_.near_[k];
    if (a.empty()) return 0;
    const float u = (x / kBlock - kWest - land_.x0) / kCell - .5f, v = (z / kBlock + kNorth - land_.z0) / kCell - .5f;
    if (u < 0 || v < 0 || u >= land_.cx - 1.001f || v >= land_.cz - 1.001f) return 0;
    const int i = int(u), j = int(v);
    const float f = u - i, h = v - j;
    const float* p = &a[size_t(i) * land_.cz + j];
    return (p[0] * (1 - f) + p[land_.cz] * f) * (1 - h) + (p[1] * (1 - f) + p[land_.cz + 1] * f) * h;
}
// How much of the way from here to there a hill leaves open: 1 .. 0. The highest edge in the way decides (Maekawa's curve at 500 Hz).
float over_land(const float* a, const float* b) {
    if (!land_.on || (a[2] >= 0 && b[2] >= 0)) return 1;
    const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2], l = std::sqrt(dx * dx + dz * dz) / kM;
    if (l < 12) return 1;
    const int n = (std::min)(40, int(l / 6) + 3);
    float worst = 0;
    for (int i = 1; i < n; ++i) {
        const float t = float(i) / n, z = a[2] + dz * t;
        if (z > 0) continue;                            // the town is the rays' business
        const float over = (land_high(a[0] + dx * t, z) - (a[1] + dy * t)) / kM;
        if (over > .2f) worst = (std::max)(worst, over * over * (1 / (l * t) + 1 / (l * (1 - t))) * 2 / .69f);
    }
    if (worst <= 0) return 1;
    const float less = 10 * std::log10(3 + 20 * worst) - 5;
    return (std::max)(0.f, 1 - less / 20);
}

// ---------------------------------------------------------------------------------------------- what the ground says
// 1 in the middle of much of it, fading over so many cells.
std::vector<float> spread(const std::vector<float>& in, int nx, int nz, float cells) {
    std::vector<float> a = in;
    const float k = std::exp(-1 / cells), one = (1 - k) / (1 + k);
    std::vector<float> line(size_t((std::max)(nx, nz)));
    for (int axis = 0; axis < 2; ++axis) {
        const int m = axis ? nz : nx, many = axis ? nx : nz, step = axis ? 1 : nz;
        for (int q = 0; q < many; ++q) {
            float* p = &a[size_t(axis ? q * nz : q)];
            float s = 0;
            for (int i = 0; i < m; ++i) { s = s * k + p[i * step]; line[size_t(i)] = s; }
            s = 0;
            for (int i = m; i-- > 0;) { const float was = p[i * step]; line[size_t(i)] = one * (line[size_t(i)] + s); s = (s + was) * k; }
            for (int i = 0; i < m; ++i) p[i * step] = line[size_t(i)];
        }
    }
    return a;
}
void stand(Spot what, float level_x, float level_z, float metres, uint8_t more = 0) {
    Place q{};
    q.p[0] = plan_x(level_x); q.p[2] = plan_z(level_z);
    q.p[1] = land_high(q.p[0], q.p[2]) + metres * kM;
    q.what = what; q.more = more;
    q.seed = (uint32_t(land_.place.size()) + 7) * 2654435761u;
    q.seed ^= q.seed >> 15;
    land_.place.push_back(q);
}
void settle() {
    using country::Kind;
    Country& c = land_;
    const auto at = [&](float lx, float lz) { return land_kind(plan_x(lx), plan_z(lz)); };
    c.cx = (c.nx - 1) / (2 * kCell); c.cz = (c.nz - 1) / (2 * kCell);
    std::vector<float> much[Country::Nears];
    for (auto& a : much) a.assign(size_t(c.cx) * c.cz, 0.f);
    for (int i = 0; i < c.cx * kCell * 2; ++i) for (int j = 0; j < c.cz * kCell * 2; ++j) {
        const uint8_t k = c.kind[size_t(i) * c.nz + j];
        const int to = k == Kind::Wood ? Country::Leaves : k == Kind::Hedge ? Country::Hedges : k == Kind::Barley ? Country::Corn : k == Kind::Hay ? Country::Meadow : -1;
        if (to >= 0) much[to][size_t(i / (2 * kCell)) * c.cz + j / (2 * kCell)] += 1.f / (4 * kCell * kCell);
    }
    // A wood is not full of trunks and a hedge is a line: what counts as all of it differs.
    static const float all[Country::Nears] = {2.6f, 9.f, 1.15f, 1.15f}, wide[Country::Nears] = {3.f, 1.6f, 1.6f, 2.5f};
    for (int k = 0; k < Country::Nears; ++k) {
        c.near_[k] = spread(much[k], c.cx, c.cz, wide[k]);
        for (float& v : c.near_[k]) v = (std::min)(1.f, v * all[k]);
    }
    c.place.clear();
    const auto rough = [&](int i, int j) { return float((uint32_t(i * 73856093) ^ uint32_t(j * 19349663)) * 2654435761u >> 16) / 65536.f; };
    // Larks: over open crops and hay, each over ground of his own, and none beside a wood.
    for (int i = 0; i < 6; ++i) for (int j = 0; j < 12; ++j) {
        const float x = -36 + 32.f * i + 14 * rough(i, j), z = 96 + 32.f * j + 14 * rough(j, i + 9);
        const int k = at(x, z);
        if ((k == Kind::Barley || k == Kind::Hay || k == Kind::Plough || (k == Kind::Grass && land_high(plan_x(x), plan_z(z)) > 2600)) && land_near(Country::Leaves, plan_x(x), plan_z(z)) < .25f)
            stand(S_lark, x, z, 38 + 26 * rough(i + 3, j));
    }
    // One bird's stretch of hedge, one bird's piece of wood.
    std::vector<std::array<float, 2>> hedge, wood;
    const auto thin = [&](std::vector<std::array<float, 2>>& got, float x, float z, float apart) {
        for (const auto& q : got) if ((q[0] - x) * (q[0] - x) + (q[1] - z) * (q[1] - z) < apart * apart) return false;
        got.push_back({x, z});
        return true;
    };
    for (float x = -47; x < 157; x += 1.5f) for (float z = 10; z < 486; z += 1.5f) {
        const int k = at(x, z);
        if (k == Kind::Hedge && thin(hedge, x, z, 24)) stand(S_hedge, x, z, 2.2f, uint8_t(hedge.size() % 6));
        else if (k == Kind::Wood && land_near(Country::Leaves, plan_x(x), plan_z(z)) > .3f && thin(wood, x, z, 26)) {
            stand(S_wood, x, z, 9, uint8_t(wood.size() % 12));
            if (wood.size() % 7 == 2) stand(S_fox, x + 3, z, .5f);
        }
    }
    // The brook, wherever it runs between its banks.
    for (float x = -46; x < 157; x += 3) {
        float mid = 0; int n = 0;
        for (float z = 138; z < 172; z += .5f) if (at(x, z) == Kind::Water && land_high(plan_x(x), plan_z(z)) > -1800) { mid += z; ++n; }
        if (n) stand(S_brook, x, mid / n, .2f, uint8_t(rough(int(x), 3) * 255));
    }
    stand(S_weir, 84.8f, 149.2f, .3f, 90);              // under the arch it is louder
    stand(S_weir, -25.5f, 157.5f, .5f, 255);            // the mill race
    stand(S_mill, -26.f, 156.5f, 1.5f);
    // The sea's edge from the old cove to Kingsmere: from there it comes, wherever one stands.
    for (float z = 60; z < 486; z += 9) {
        float x = 134;
        while (x < 210 && !(at(x, z) == Kind::Water && at(x + 3, z) == Kind::Water && at(x + 8, z) == Kind::Water)) x += .5f;
        if (x >= 206) continue;
        // The belt where it breaks, a little way out: the edge of the cliff must not hide all of it.
        // The old cove (z below 104) has sounds of the level's own near by: ours begins where they end.
        stand(S_shore, x + kSurf, z, 0, z < 104 ? 2 : at(x - 4, z) == Kind::Sand || at(x - 7, z) == Kind::Sand ? 1 : 0);
        c.place.back().p[1] = -2560 + 4 * kM;
    }
    // Sheep in the combe, on the light field and under the hare; cows in the mill lea and the cowleaze (laras_home/shire/life.py).
    for (const auto& q : {std::array<float, 2>{35, 361}, {130, 320}, {-24, 250}}) for (int i = 0; i < 3; ++i) stand(S_sheep, q[0] + 6 * std::sin(2.1f * i), q[1] + 6 * std::cos(2.1f * i), .7f);
    for (const auto& q : {std::array<float, 2>{0, 120}, {10, 226}}) for (int i = 0; i < 2; ++i) stand(S_cows, q[0] + 7 * std::sin(3.f * i), q[1] + 7 * std::cos(3.f * i), 1.4f);
    // The manor's gardens: the field knows no hedges there, the birds do.
    stand(S_hedge, 84, 18, 5, 1); stand(S_hedge, 116, 14, 4, 4); stand(S_hedge, 92, 60, 3, 1); stand(S_hedge, 124, 58, 5, 5); stand(S_hedge, 62, 28, 2, 2); stand(S_hedge, 34, 27, 3, 4); stand(S_wood, 100, 40, 8, 0);
    stand(S_yard, 13, 192, 1.5f); stand(S_barn, -5, 312, 2); stand(S_barn, 4, 184, 3);
    stand(S_swallows, 12, 198, 6); stand(S_swallows, -5, 322, 6); stand(S_swallows, -23, 154, 5); stand(S_swallows, 76, 45, 6);
    stand(S_blossom, 2, 310, 3); stand(S_blossom, -14, 330, 3);
    stand(S_rooks, 74, 246, 17); stand(S_rooks, -40, 330, 15); stand(S_rooks, -8, 420, 15); stand(S_rooks, -26, 68, 15);
    stand(S_gulls, 161, 326, 10); stand(S_gulls, 163, 402, 10); stand(S_gulls, 172, 172, 9); stand(S_gulls, 172, 224, 9);
    stand(S_tower, 113, 82.5f, 0); c.place.back().p[1] = 11560;
    stand(S_light, 149, 324, 22); stand(S_post, 113, 476, 8);
    stand(S_field, -8, 282, 1.6f, 0); stand(S_field, 69, 452, 1.6f, 0); stand(S_field, 56, 118, 1.6f, 1); stand(S_field, 122, 369, 1.6f, 1);
    stand(S_field, 72, 341, 1.6f, 2); stand(S_field, 49, 174, 1.6f, 2);
    stand(S_downs, -90, 250, 4);
}

// ---------------------------------------------------------------------------------------------- the year out there
enum Season { Larks, Hedgerow, Finch, Cuckoos, Swallow_, Rooks, Flock, Yard, Pheasants, Foxes, Hoppers, Cricket, Tractor_, Bees, Milking, Guns, Seasons };
float g_field[Seasons];
float in_days(int d, float a, float b, float soft = 12) { return ease((d - a) / soft + .5f) * ease((b - d) / soft + .5f); }
// The harvest is on 10 August, for the country's picture as well: until then the barley stands, after it there is stubble.
constexpr int kHarvest = 221;
float corn_stands(int day) { return in_days(day, 128, 300, 30) * (day < kHarvest ? 1.f : 0.f); }
void field_live(const Day& d, const World& w) {
    const float h = d.hour, light = span(h, d.rise, d.set, 1.f), dry = 1 - (std::min)(1.f, w.rain * 1.6f), calm = 1 - .7f * ease((w.wind - .45f) / .35f);
    const auto air = year::air(d.day, h);
    float* a = g_field;
    const float early = ease((h - d.rise + 1.6f) / .8f);       // he is up before the sun
    a[Larks] = (1 - .8f * air.fog) * in_days(d.day, 38, 205, 24) * early * ease((d.set - h + .3f) / .6f) * (.55f + .45f * peak(h, d.rise + 1.f, 2.5f)) * dry * calm;
    a[Hedgerow] = in_days(d.day, 70, 250, 20) * light * dry;
    a[Finch] = in_days(d.day, 40, 188, 18) * (.5f * light + .5f * peak(h, d.rise + .3f, 1.2f)) * dry;
    a[Cuckoos] = in_days(d.day, 106, 172, 10) * (.35f * light + .65f * peak(h, d.rise + .5f, 1.6f)) * dry * calm;
    a[Swallow_] = in_days(d.day, 104, 268, 14) * light * (1 - .6f * w.rain);
    a[Rooks] = light * (.35f + .65f * in_days(d.day, 45, 145, 16)) + .9f * peak(h, d.set - .3f, .55f) + .5f * peak(h, d.rise, .5f);
    a[Flock] = (.28f * light + .5f * peak(h, d.rise + .4f, 1.f) + .5f * peak(h, d.set - .5f, 1.f) + .04f) * (1 + .9f * in_days(d.day, 58, 135, 20));
    a[Yard] = light;
    a[Pheasants] = .10f * light + .8f * peak(h, d.rise - .1f, .5f) + .9f * peak(h, d.set + .1f, .4f);
    a[Foxes] = span(h, d.set + 1.5f, d.rise + 23, 1.f) * (d.day < 60 || d.day > 335 ? 1.f : .2f) * dry;
    a[Hoppers] = in_days(d.day, 182, 262, 16) * light * ease((air.warm - 16) / 5) * dry * (1 - .5f * air.cloud);
    a[Cricket] = in_days(d.day, 190, 275, 18) * span(h, d.set + .4f, 27.f, 1.f) * ease((air.warm - 11) / 5) * dry;
    a[Tractor_] = d.sunday() || d.hush > .3f ? 0 : span(h, 7.6f, (std::min)(17.4f, d.set + .3f), .2f) * (1 - span(h, 12.2f, 13.f, .1f)) * (w.rain > .12f || w.cover > .1f ? 0.f : 1.f);
    a[Bees] = in_days(d.day, 112, 215, 12) * light * ease((air.warm - 12) / 5) * dry * calm;
    a[Milking] = (std::max)(span(h, 5.7f, 7.3f, .2f), span(h, 16.3f, 17.8f, .2f));
    a[Guns] = d.saturday() && (d.day > 304 || d.day < 32) ? span(h, 9.6f, 15.2f, .3f) * (1 - span(h, 12.2f, 13.2f, .1f)) : 0;
}

// ---------------------------------------------------------------------------------------------- beds of the ground
void land_bed(citymix::Scene& out, int k, Snd s, float want, float here, float gx, float gz, float top) {
    const auto* q = group(s);
    Country& c = land_;
    float& now = c.now[k];
    now += (std::min)(.03f, (std::max)(-.03f, want - now));
    if (!q || now < .010f) return;
    const float own = 1.3f + float(k) * 2.4f;
    float* e = c.dir[k];
    e[0] += .08f * (gx + .12f * std::sin(own) - e[0]);
    e[1] += .08f * (gz + .12f * std::cos(own) - e[1]);
    const float much = std::sqrt(e[0] * e[0] + e[1] * e[1]) + 1e-6f, one_side = (std::min)(1.f, much / (here + .15f));
    const float wide = (1 - .66f * one_side) * kPi * 2 / 3, nx = e[0] / much, nz = e[1] / much;
    for (int h = 0; h < 3 && out.count < citymix::kPlays; ++h) {
        const float cs = std::cos(wide * float(h - 1)), sn = std::sin(wide * float(h - 1)), dx = nx * cs + sn * nz, dz = nz * cs - sn * nx;
        Play& v = out.play[out.count++];
        v = Play();
        v.key = 0x41000000u + uint32_t(k) * 4 + uint32_t(h);
        v.clip = uint16_t(q->first);
        v.flags = uint8_t(q->flags); v.bus = citymix::Beds;
        v.gain = q->level * now * .61f * (1 - .6f * g.w.cover);
        v.side = (dx * g.right[0] + dz * g.right[1]) * .80f;
        v.ahead = dx * g.w.look[0] + dz * g.w.look[1];
        v.cut = top * (.35f + .65f * (std::min)(1.f, here * 1.5f)) * (v.ahead < 0 ? .8f : 1.f);
        v.pitch = 1.f - .012f * float(h);
        v.send = .10f;
    }
    const size_t used = strlen(g.stats.beds);
    if (used < 130) sprintf_s(g.stats.beds + used, sizeof g.stats.beds - used, "%s %.2f ", q->name, now);
}
bool c_rain() { return land_.now[5] > 0; }              // it dies away under the leaves
void land_beds(citymix::Scene& out) {
    const float x = g.w.ear[0], z = g.w.ear[2], r = 10 * kBlock, w = g.w.wind * g.gust * (1 - .75f * land_.shelter);
    const float low = 1 - ease((g.w.ear[1] - land_high(x, z)) / kM / 40 - .3f);      // from a tower or a hill top the field is far down
    const auto side = [&](int k, float* d) { d[0] = land_near(k, x + r, z) - land_near(k, x - r, z); d[1] = land_near(k, x, z + r) - land_near(k, x, z - r); };
    float d[2];
    const auto leaf = year::leaves(g.day.day);
    const float trees = land_near(Country::Leaves, x, z), hedge = land_near(Country::Hedges, x, z), corn = land_near(Country::Corn, x, z), hay = land_near(Country::Meadow, x, z);
    side(Country::Leaves, d);
    const float bare = (std::min)(1.f, trees + .55f * hedge);
    land_bed(out, 0, bed_leaves, leaf.many * bare * (std::max)(0.f, w * 1.6f - .10f) * low, bare, d[0], d[1], 16000);
    land_bed(out, 1, bed_twigs, (1 - leaf.many) * (std::min)(1.f, trees * .8f + hedge) * (std::max)(0.f, w * 1.7f - .16f) * low, bare, d[0], d[1], 14000);
    side(Country::Corn, d);
    const float stands = corn_stands(g.day.day);
    land_bed(out, 2, bed_barley, corn * (.15f + .85f * stands) * (std::max)(0.f, w * 1.7f - .07f) * (1 - .5f * g.w.wet) * low, corn, d[0], d[1], 17000);
    side(Country::Meadow, d);
    const float out_ = z < 0 ? 1.f : std::exp(-z / (8 * kBlock)), grass = out_ * (std::max)(hay, .35f * (std::max)(corn, .5f));
    land_bed(out, 3, hoppers, g_field[Hoppers] * grass * low, hay, d[0], d[1], 19000);
    if (g.w.rain > .03f || c_rain()) land_bed(out, 5, rain_leaf, std::sqrt(g.w.rain) * .7f * (.15f + .85f * leaf.many) * (std::min)(1.f, .12f * (z < 0 ? 1.f : 0.f) + trees + .5f * hedge + .4f * corn * stands) * low, (std::max)(trees, .3f), 0, 0, 15000);
    side(Country::Hedges, d);
    land_bed(out, 4, crickets, g_field[Cricket] * out_ * (.30f + .7f * (std::max)(hedge, .6f * hay)) * low, hedge, d[0], d[1], 15000);
}
// The place itself: no walls, but a wood holds a sound for a moment, and under the brow of a hill the wind goes over one.
void land_room(citymix::Scene& out) {
    Country& c = land_;
    const float* e = g.w.ear;
    const float trees = land_near(Country::Leaves, e[0], e[2]);
    c.wood += .05f * (trees - c.wood);
    if (g.tick % 6 == 0) {
        float s = 0;
        for (const float m : {9.f, 22.f, 45.f, 90.f}) {
            const float up = (land_high(e[0] + g.w.from[0] * m * kM, e[2] + g.w.from[1] * m * kM) - e[1]) / kM;
            s = (std::max)(s, ease(up / (.14f * m)));
        }
        // A hedge on the windward side, or standing in the wood itself.
        s = (std::max)(s, .6f * land_near(Country::Hedges, e[0] + g.w.from[0] * 4 * kM, e[2] + g.w.from[1] * 4 * kM));
        s = (std::max)(s, .55f * trees);
        c.shelter += .12f * (s - c.shelter);
    }
    citymix::Room& r = out.room;
    for (int k = 0; k < 8; ++k) {
        const float a = float(k) * kPi / 4;
        r.tap[k].delay = .045f + .021f * float((k * 5) % 8);                          // trunks: many, small, from everywhere
        r.tap[k].gain = .05f * c.wood;
        r.tap[k].side = std::sin(a) * g.right[0] + std::cos(a) * g.right[1];
    }
    r.cut = 3200; r.tail = .5f + .9f * c.wood; r.wet = .015f + .10f * c.wood; r.bright = 2400;
    if (rnd() < .02f) g.gust_aim = rnd(.45f, 1.75f);
    g.gust += (g.gust_aim - g.gust) * .025f;
    const float w = g.w.wind * g.gust, open = 1 - .75f * c.shelter, high = (std::min)(1.f, (std::max)(0.f, (e[1] - 3500) / 7000));
    out.wind.low = w * w * (.75f * open + .5f * high) * .5f;
    out.wind.body = w * w * (.85f * open + .4f * high) * .5f;
    out.wind.howl = .7f * (std::max)(0.f, w - .45f) * (.05f + .25f * c.wood) * .5f;
    out.wind.pitch = 240 + 380 * w + 90 * std::sin(g.t * .7f);
    out.wind.side = g.w.from[0] * g.right[0] + g.w.from[1] * g.right[1];
}

// ---------------------------------------------------------------------------------------------- everything with a place
void now_and_then(Place& q, float much, float every, Snd one, Snd two, Snd three, float gain, int take = -1) {
    if (much < .012f) { if (q.next < g.t) q.next = g.t + rnd(.2f, 1) * every; return; }
    if (q.next == 0) q.next = g.t + rnd(0, 1) * every / (std::max)(much, .05f);
    q.next = (std::min)(q.next, g.t + 2 * every / much);
    if (g.t < q.next) return;
    const float r = rnd();
    const Snd s = two == None || r < .6f ? one : three == None || r < .85f ? two : three;
    shoot(s, q.p, gain * rnd(.6f, 1.f), citymix::Things, take);
    q.next = g.t + rnd(.4f, 1.7f) * every / (std::max)(much, .02f);
}
void church(const Place& q) {
    if (g.day.hush > .5f && g.day.month == 9) return;
    if (new_hour()) for (int i = 0, n = strikes(); i < n; ++i) toll(.05f + 3.1f * i, bell_church, 0, 1, q.p, 0x50000030u + uint32_t(i % 3));
    // Six ringers for five bells, Sunday before service: rounds and nothing cleverer.
    const float h = g.day.hour;
    if (!g.day.sunday() || h < 10.2f || h > 10.8f) return;
    static float next = 0;
    static int at = 0;
    if (next < g.t - 3 || next > g.t + 3) next = g.t;
    while (g.t >= next) {
        toll(rnd(0, .035f), bell_peal, 3 + at, rnd(.5f, .62f), q.p, 0x50000040u + uint32_t(at), 1.189f);
        next += .37f;
        if (++at == 5) { at = 0; static bool hand = false; if ((hand = !hand) == false) next += .37f; }
    }
}
void land_points() {
    Country& c = land_;
    const float* a = g.act;
    const float* f = g_field;
    const bool beasts = g.t - c.beasts_at < 1;
    // The sea comes from its four nearest pieces, wide apart; the brook from the two nearest.
    struct Near_ { int i; float d; } shore[4], water[3];
    int shores = 0, waters = 0;
    for (int i = 0; i < int(c.place.size()); ++i) {
        Place& q = c.place[size_t(i)];
        const float d = dist(q.p);
        const uint32_t key = 0x18000000u + uint32_t(i) * 4;
        float p[3];
        switch (Spot(q.what)) {
        case S_lark: {
            if (d > 480) break;
            // Up for three minutes, then a stone, then the grass for as long again.
            const float turn = 140 + float(q.seed % 120), rest = turn * (1.5f + float(q.seed / 7 % 10) * .1f - f[Larks]);
            const float t = std::fmod(g.t + float(q.seed % 997), turn + rest);
            const float up = t < turn ? ease(t / 9) * ease((turn - t) / 3) : 0.f;
            q.level += .05f * ((f[Larks] > .03f && (g.t > c.hush || d > 220) ? up * (.5f + .5f * f[Larks]) : 0.f) - q.level);
            if (q.level < .01f) break;
            memcpy(p, q.p, sizeof p);
            p[0] += std::sin(g.t * .11f + float(q.seed % 7)) * 14 * kM; p[2] += std::cos(g.t * .083f + float(q.seed % 5)) * 14 * kM;
            hum(key, lark, p, q.level, .96f + .01f * float(q.seed % 9));
            break;
        }
        case S_hedge:
            if (d > 230) break;
            switch (q.more) {
            case 0: case 3: now_and_then(q, f[Hedgerow], 13, yellowhammer, None, None, 1); break;
            case 1: now_and_then(q, (std::max)(a[Dawn], a[Robins]), 9, a[Dawn] > a[Robins] ? blackbird : robin, None, None, 1); break;
            case 2: now_and_then(q, a[Sparrows], 9, sparrow, None, None, 1); break;
            case 4: now_and_then(q, f[Finch], 10, chaffinch, None, None, 1); break;
            default: now_and_then(q, a[Robins], 11, robin, None, None, 1); break;
            }
            break;
        case S_wood:
            if (d > 560) break;
            switch (q.more) {
            case 0: case 5: now_and_then(q, a[Doves], 24, pigeon_wood, None, None, 1); break;
            case 1: case 7: now_and_then(q, f[Finch], 9, chaffinch, None, None, 1); break;
            case 2: now_and_then(q, f[Cuckoos], 38, cuckoo, None, None, 1, g.day.day > 155 ? 2 : int(q.seed % 2)); break;
            case 3: case 9: now_and_then(q, a[Owls], 45, owl, None, None, 1); break;
            case 4: now_and_then(q, f[Pheasants], 55, pheasant, None, None, 1); break;
            case 6: case 10: now_and_then(q, a[Dawn], 9, blackbird, None, None, 1); break;
            case 8: now_and_then(q, a[Crows], 28, crow, None, None, 1); break;
            default: now_and_then(q, a[Robins], 10, robin, None, None, 1); break;
            }
            break;
        case S_rooks:
            if (d > 500) break;
            q.level += .02f * ((std::min)(1.f, f[Rooks]) - q.level);
            hum(key, rookery, q.p, .15f * f[Yard] + q.level * (.25f + .75f * in_days(g.day.day, 45, 145, 16) + .6f * peak(g.day.hour, g.day.set - .3f, .55f)));
            now_and_then(q, f[Rooks], 5, rook, rook, jackdaw, 1);
            break;
        case S_sheep:
            if (d > 340 || beasts) break;
            now_and_then(q, f[Flock], 14, sheep, in_days(g.day.day, 52, 140, 10) > .5f ? lamb : sheep, None, 1);
            break;
        case S_cows:
            if (d > 440 || beasts) break;
            now_and_then(q, .3f * f[Yard] + .7f * f[Milking], 40, cow, None, None, 1);
            break;
        case S_yard:
            if (d > 460) break;
            hum(key, milker, q.p, f[Milking]);
            now_and_then(q, f[Yard], 6, d < 70 ? hens : None, None, None, 1);
            // Whoever else lives there, each with a clock of its own in `level`, counted in seconds.
            if (g.t > q.level) {
                const float r = rnd(), dawn = peak(g.day.hour, g.day.rise - .4f, 1.3f);
                const Snd s = r < .62f * dawn + .08f * f[Yard] ? cockerel : r < .5f ? cow : r < .62f ? gate : r < .70f && a[Dogs] > .4f ? dog : None;
                if (s != None) shoot(s, q.p, s == cow ? .8f + .4f * f[Milking] : 1.f);
                q.level = g.t + rnd(9, 34);
            }
            break;
        case S_gulls: if (d < 430) now_and_then(q, a[Gulls], 10, gull_mew, gull_long, gull_laugh, 1); break;
        case S_swallows: if (d < 80) now_and_then(q, f[Swallow_], 5, swallow, None, None, 1); break;
        case S_barn: if (d < 60) now_and_then(q, (std::max)(0.f, g.w.wind * g.gust - .25f) * 1.5f, 9, creak, None, None, 1); break;
        case S_tower:
            church(q);
            if (d < 300) now_and_then(q, f[Yard] * .8f + .5f * peak(g.day.hour, g.day.set - .4f, .5f), 11, jackdaw, None, None, 1);
            break;
        case S_brook: {
            if (d > 78) break;
            const Near_ me{i, d};
            int at = waters < 3 ? waters++ : 3;
            while (at > 0 && water[at - 1].d > d) { if (at < 3) water[at] = water[at - 1]; --at; }
            if (at < 3) water[at] = me;
            break;
        }
        case S_weir: hum(key, weir, q.p, (.10f + .35f * float(q.more) / 255) * (1 + .7f * g.w.wet)); break;
        case S_mill: hum(key, mill_wheel, q.p, 1); break;
        case S_shore: {
            const Near_ me{i, d};
            if (d > 1300) break;
            int at = shores;
            while (at > 0 && shore[at - 1].d > d) --at;
            // Not two from the same few yards: the nearest stands for its neighbours.
            bool close = false;
            for (int k = 0; k < at; ++k) close |= std::hypot(c.place[size_t(shore[k].i)].p[0] - q.p[0], c.place[size_t(shore[k].i)].p[2] - q.p[2]) < 26 * kBlock;
            if (close || at >= 4) break;
            for (int k = (std::min)(shores, 3); k > at; --k) shore[k] = shore[k - 1];
            shore[at] = me;
            shores = (std::min)(4, shores + 1);
            break;
        }
        case S_light:
            // Two long ones and a short pause, a tone lower than Kingsmere's own.
            if (d < 2000 && fog(g.day.day, g.day.hour) > .25f && g.t > q.next) {
                for (int k = 0; k < 2; ++k) if (Shot* s = shoot(horn_fog, q.p, .35f, citymix::Things, 0, 6.5f * float(k))) s->pitch = .84f;
                q.next = g.t + 60;
            }
            break;
        case S_post: hum(key, hum_mains, q.p, 1.5f); hum(key + 1, wires, q.p, (std::max)(0.f, g.w.wind * g.gust - .25f) * 1.2f, .9f + .3f * g.w.wind * g.gust); break;
        case S_blossom: hum(key, bees, q.p, f[Bees] * in_days(g.day.day, 112, 140, 8)); break;
        case S_fox: if (d < 640) now_and_then(q, f[Foxes], 85, fox, g.day.day < 45 || g.day.day > 350 ? vixen : None, None, 1); break;
        case S_field: {
            // Up the field and down again at a walk and a half; at the headland he lifts it and turns.
            const int day = g.day.day;
            const bool turn_ = q.more == 0 ? (day > 253 && day < 325) || (day > 60 && day < 106) : q.more == 1 ? day > 156 && day < 178 : day >= kHarvest - 2 && day < kHarvest + 9;
            const float work = beasts || !turn_ || (unsigned(day) + q.seed) % 3 == 0 ? 0.f : f[Tractor_];
            q.level += .02f * (work - q.level);
            if (q.level < .02f || d > 640) break;
            const float long_ = 46, t = std::fmod(g.t * .031f + float(q.seed % 100) * .01f, 1.f) * 2, at = t < 1 ? t : 2 - t, ends = ease((std::min)(at, 1 - at) / .06f);
            p[0] = q.p[0] + (at - .5f) * long_ * kBlock * .55f; p[2] = q.p[2] + std::sin(g.t * .003f) * 8 * kBlock;
            p[1] = land_high(p[0], p[2]) + 1.6f * kM;
            hum(key, tractor, p, q.level * (.55f + .45f * ends) * (q.more == 2 ? 1.4f : 1.f), (q.more == 2 ? .82f : 1.f) * (.72f + .28f * ends));
            break;
        }
        case S_downs: {
            // Bangs from the far side: the gas gun against the rooks, and Saturdays in winter.
            const int day = g.day.day;
            const float scare = (day > 50 && day < 108) || (day > 182 && day < kHarvest) ? f[Tractor_] > 0 || g.day.sunday() ? span(g.day.hour, 7, 19, .3f) : 0.f : 0.f;
            if (g.t > c.scare && (scare > .3f || f[Guns] > .3f)) {
                const float b = rnd(0, 2 * kPi), m = rnd(330, 700) * kM, at[3] = {g.w.ear[0] + std::sin(b) * m, g.w.ear[1] + 6 * kM, g.w.ear[2] + std::cos(b) * m};
                const bool guns = f[Guns] > .3f;
                for (int k = 0, n = guns ? 1 + int(rnd() * 5) : 1; k < n && at[2] < 0; ++k) shoot(scarer, at, guns ? .5f : 1.f, citymix::Things, guns ? 0 : -1, float(k) * rnd(.5f, 2.2f));
                c.scare = g.t + (guns ? rnd(15, 90) : rnd(200, 480));
            }
            break;
        }
        default: break;
        }
    }
    // Loud after rain, louder where it narrows.
    for (int k = 0; k < waters; ++k) {
        const Place& q = c.place[size_t(water[k].i)];
        hum(0x18000000u + uint32_t(water[k].i) * 4, brook, q.p, (.35f + .4f * float(q.more) / 255) * (1 + .6f * g.w.wet) * (k == 2 ? .5f : 1.f), .94f + .1f * float(q.seed % 11) / 11);
    }
    const float night = 1 + .35f * span(g.day.hour, g.day.set, g.day.rise + 24, 2.f);                  // it carries further then
    for (int k = 0; k < shores; ++k) {
        Place& q = c.place[size_t(shore[k].i)];
        const float own = q.more == 2 ? ease((shore[k].d - 24) / 30) : 1.f;
        hum(0x18000000u + uint32_t(shore[k].i) * 4, surf_far, q.p, own * (.55f + .75f * a[Swell]) * night * (k ? .7f : 1.f), 1 - .02f * float(k));
        if (q.more != 2 && shore[k].d < 380 && g.t > q.next) {
            const float edge[3] = {q.p[0] - (kSurf - 1) * kBlock, -2560 + kM, q.p[2]};
            if (q.next > 0) shoot(wave, edge, (.5f + .7f * a[Swell]) * (q.more ? 1.f : .7f));
            q.next = g.t + rnd(5, 11);
        }
    }
    // Whatever moves out there and has a voice.
    if (beasts) for (const Animal& b : c.beast) {
        static const Snd say[Animal::Kinds] = {sheep, cow, rook, dog, lark, None, lamb};
        static const float every[Animal::Kinds] = {22, 45, 8, 60, 0, 0, 12};
        const int k = b.kind < Animal::Kinds ? b.kind : 0;
        const uint32_t key = 0x19000000u + (b.id & 0xffffff);
        if (b.kind == Animal::Tractor) { hum(key, tractor, b.p, (std::max)(.35f, b.loud), .55f + .45f * b.loud); continue; }
        if (say[k] == None || !group(say[k]) || dist(b.p) > group(say[k])->reach) continue;
        if (b.kind == Animal::Lark) { hum(key, lark, b.p, f[Larks] > .03f ? b.loud : 0.f); continue; }
        auto* v = &c.voice[b.id < 200 ? b.id : 200 + b.id % 56];
        if (v->id != b.id) { v->id = b.id; v->next = g.t + rnd(0, every[k]); }
        const float much = k == 0 || k == 6 ? f[Flock] : k == 2 ? f[Rooks] : k == 1 ? .3f + .5f * f[Milking] : a[Dogs];
        if (g.t < v->next || much < .02f) continue;
        shoot(say[k], b.p, rnd(.6f, 1.f) * (.55f + .45f * b.loud));
        v->next = g.t + rnd(.4f, 1.8f) * every[k] / (std::max)(much, .05f);
    }
    // On a fine day somebody has the aeroplane out.
    c.plane_in -= kStep * (g.w.rain < .05f && g.w.wind < .5f ? 1.f : 0.f) * span(g.day.hour, 9.5f, (std::min)(18.f, g.day.set - .5f), .5f) * (g.day.sunday() || g.day.saturday() ? 2.f : .7f) *
                  (.3f + .7f * in_days(g.day.day, 90, 285, 30));
    if (c.plane_in < 0 && c.plane_at <= 0) {
        const float b = rnd(0, 2 * kPi), s = rnd(-1, 1);
        c.plane_v[0] = std::sin(b) * 46 * kM * kStep; c.plane_v[1] = 0; c.plane_v[2] = std::cos(b) * 46 * kM * kStep;
        c.plane[0] = g.w.ear[0] - std::sin(b) * 2500 * kM + std::cos(b) * s * 700 * kM; c.plane[1] = g.w.ear[1] + rnd(320, 520) * kM;
        c.plane[2] = g.w.ear[2] - std::cos(b) * 2500 * kM - std::sin(b) * s * 700 * kM;
        c.plane_at = 110; c.plane_in = rnd(260, 700);
    }
    if (c.plane_at > 0) {
        c.plane_at -= kStep;
        const float to[3] = {c.plane[0] - g.w.ear[0], c.plane[1] - g.w.ear[1], c.plane[2] - g.w.ear[2]}, l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]) + 1;
        const float away_ = (c.plane_v[0] * to[0] + c.plane_v[2] * to[2]) / l / (kM * kStep);
        for (int k = 0; k < 3; ++k) c.plane[k] += c.plane_v[k];
        hum(0x1A000000u, plane, c.plane, ease(c.plane_at / 10) * ease((110 - c.plane_at) / 10), kAir / (kAir + away_));
    }
}
// A gun out there: the hill gives it back, the rooks go up, and for the best part of a minute nobody sings.
void land_shot(const float at[3]) {
    Country& c = land_;
    const float b = rnd(0, 2 * kPi), m = rnd(150, 260) * kM, hill[3] = {at[0] + std::sin(b) * m, at[1] + 20 * kM, (std::min)(at[2] + std::cos(b) * m, -10.f * kM)};
    shoot(scarer, hill, .30f, citymix::Feet, 0, m / kM / kAir);
    c.hush = g.t + rnd(30, 60);
    int flocks = 0;
    for (Place& q : c.place) {
        const float d = dist(q.p);
        if (q.what == S_rooks && d < 330) {
            for (int k = 0; k < 5; ++k) shoot(rook, q.p, rnd(.8f, 1.2f), citymix::Things, -1, rnd(.3f, 3.f));
            shoot(wings, q.p, 1.4f, citymix::Things, -1, rnd(.2f, .6f));
        } else if (q.what == S_tower && d < 200) for (int k = 0; k < 3; ++k) shoot(jackdaw, q.p, 1, citymix::Things, -1, rnd(.3f, 2.f));
        else if ((q.what == S_hedge || q.what == S_wood) && d < 130) {
            if (flocks++ < 2 && d < 50) shoot(q.what == S_wood ? pheasant : wings, q.p, 1, citymix::Things, -1, rnd(.15f, .7f));
            q.next = g.t + rnd(25, 60);
        }
    }
}
