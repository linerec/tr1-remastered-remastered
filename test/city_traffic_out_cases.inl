// The checks of the country's roads and of the number 9. Included by city_traffic_cases.inl, inside its namespace.
// Everything here needs a city file with country.py's lanes; GYM_LND names the ground it lies on.
constexpr float kLevelX = 180, kLevelZ = -488;          // level blocks to city blocks

struct Road {                                           // what is counted along the road
    double sum = 0, steps = 0, moved = 0, wheels = 0, far_off = 0;
    float yard = 0;
    float stuck = 0, lift = 0, tilt = 0, fastest = 0;
    int most = 0, popped = 0, vanished = 0, overtakes = 0, born = 0, touched = 0, stands = 0, trouble = 0, horns = 0;
    int kinds[Kinds]{};
    std::vector<uint32_t> ids, was_over;
    std::vector<float> still, sx, sz;
    std::vector<std::pair<uint64_t, float>> pairs;
    float deepest = 0, dx = 0, dz = 0;

    void look(Rig& r, bool watched) {
        const size_t n = size_t(r.t.size());
        ids.resize(n, 0); still.resize(n, 0.f); was_over.resize(n, 0); sx.resize(n, 0.f); sz.resize(n, 0.f);
        int here = 0;
        static std::vector<std::pair<int, Box>> all;
        all.clear();
        const auto sight = [&](float x, float z) {      // the eye's own judgement, a little narrower than the driver's
            const float ex = x - r.w.ex, ez = z - r.w.ez, d = hypotf(ex, ez);
            return watched && d < r.w.far_ * .97f && ex * r.w.lx + ez * r.w.lz > (r.w.cone + .06f) * d && r.net.sees(r.w.ex, r.w.ez, x, z);
        };
        for (size_t i = 0; i < n; ++i) {
            const Vehicle& c = r.t[int(i)];
            if (c.id != ids[i] || c.doing == Nothing) {
                if (ids[i] && steps > 0 && sight(sx[i], sz[i])) {
                    ++vanished;
                    if (getenv("LOUD")) printf("  %.0f s: %u gone in sight at %.1f %.1f, eye %.1f %.1f\n", steps * kStep, ids[i], sx[i] / kBlock, sz[i] / kBlock, r.w.ex / kBlock, r.w.ez / kBlock);
                }
                if (c.doing != Nothing && steps > 0) {
                    ++born;
                    if (sight(c.now.x, c.now.z)) {
                        ++popped;
                        if (getenv("LOUD")) printf("  %.0f s: %u kind %d came in sight at %.1f %.1f, eye %.1f %.1f\n", steps * kStep, c.id, c.kind, c.now.x / kBlock, c.now.z / kBlock, r.w.ex / kBlock, r.w.ez / kBlock);
                    }
                }
                ids[i] = c.doing == Nothing ? 0 : c.id;
                still[i] = 0;
                if (c.doing == Nothing) continue;
                ++kinds[c.kind];
            }
            sx[i] = c.now.x; sz[i] = c.now.z;
            const Lane& l = r.net.lanes[c.lane];
            if (!(l.flags & Country)) continue;
            all.push_back({int(i), box_of(c)});
            here += c.doing == Driving;
            stands += c.doing == Serving;
            still[i] = c.doing == Driving && c.speed < .3f * M ? still[i] + kStep : 0.f;
            if (still[i] > stuck) {
                stuck = still[i];
                if (getenv("LOUD") && int(stuck * 30) % 900 == 0) {
                    char line[600];
                    r.t.explain(int(i), line, sizeof line);
                    printf("  %.0f s (%.1f %.1f) stands %.0f s: %s\n", steps * kStep, c.now.x / kBlock, c.now.z / kBlock, stuck, line);
                    for (int q = c.whom, d = 0; d < 4 && q >= 0 && r.t[q].doing != Nothing; ++d) { r.t.explain(q, line, sizeof line); printf("        behind %s\n", line); q = r.t[q].whom; }
                }
            }
            moved += c.doing == Driving ? c.speed * kStep : 0;
            fastest = (std::max)(fastest, c.speed);
            // Its four wheels against the ground under them.
            const Shape& b = shape(c.kind);
            const float hx = sinf(c.now.yaw), hz = cosf(c.now.yaw);
            if (c.now.z < 0) for (int k = 0; k < 4; ++k) {
                const float a = k & 1 ? b.base * .5f : -b.base * .5f, s = (k & 2 ? 1.f : -1.f) * (b.half - .12f * M);
                const float y = c.now.y + sinf(c.now.pitch) * a, g = r.net.road(c.now.x + hx * a + hz * s, c.now.z + hz * a - hx * s);
                ++wheels;
                far_off += fabsf(y - g) > .1f * M;
                if (l.flags & Yard) { yard = (std::max)(yard, fabsf(y - g)); continue; }
                if (fabsf(y - g) > lift) { const bool more = fabsf(y - g) > lift + .02f * M; lift = fabsf(y - g); if (getenv("LOUD") && more && lift > .1f * M) printf("  wheel off the ground by %.2f m at %.1f %.1f kind %d doing %d\n", lift / M, c.now.x / kBlock, c.now.z / kBlock, c.kind, c.doing); }
            }
            tilt = (std::max)(tilt, fabsf(c.now.pitch));
        }
        for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j) {
            const float ax = all[i].second.x - all[j].second.x, az = all[i].second.z - all[j].second.z;
            if (ax * ax + az * az > 12 * M * 12 * M) continue;
            const float d = overlap(all[i].second, all[j].second);
            if (d <= .05f * M) continue;
            const Vehicle &p = r.t[all[i].first], &q = r.t[all[j].first];
            const uint64_t key = uint64_t((std::min)(p.id, q.id)) << 32 | (std::max)(p.id, q.id);
            auto it = std::find_if(pairs.begin(), pairs.end(), [&](const auto& o) { return o.first == key; });
            if (it == pairs.end()) {
                pairs.push_back({key, d});
                if (getenv("LOUD")) {
                    char line[600];
                    r.t.explain(all[i].first, line, sizeof line); printf("  %.1f s touch at %.1f %.1f: %s\n", steps * kStep, p.now.x / kBlock, p.now.z / kBlock, line);
                    r.t.explain(all[j].first, line, sizeof line); printf("       and %s\n", line);
                }
            } else it->second = (std::max)(it->second, d);
            if (d > deepest) { deepest = d; dx = p.now.x; dz = p.now.z; }
        }
        // Past somebody on the other half of the road: once for every pair.
        for (const auto& a : all) {
            const Vehicle& c = r.t[a.first];
            const Lane& l = r.net.lanes[c.lane];
            if (l.kind != ::trmod::traffic::Road || l.facing < 0 || c.speed < 3 * M) continue;
            float side = 0;
            const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side);
            if (side > -.9f * kBlock) continue;
            for (const auto& b : all) {
                const Vehicle& u = r.t[b.first];
                if (u.lane != c.lane || u.id == c.id) continue;
                float o = 0;
                const float q = r.net.nearest(u.lane, u.now.x, u.now.z, o);
                if (fabsf(q - s) < 2 * M && was_over[size_t(a.first)] != u.id) { was_over[size_t(a.first)] = u.id; ++overtakes; }
            }
        }
        for (const Event& e : r.t.events()) horns += e.what == Horn;
        static std::vector<Sign> signs;
        r.t.signs(signs);
        trouble = (std::max)(trouble, int(signs.size()));
        sum += here;
        most = (std::max)(most, here);
        ++steps;
    }
};

// Twenty minutes at one place of the road, looking up and down it like somebody who waits.
void on_the_road(const char* name, float x, float z, float hour, int day, int month, float minutes, float least, float top_) {
    Rig r(x + kLevelX, z + kLevelZ, hour, 300);
    if (!r.net.ends.n) { must(false, "no country in this city file"); return; }
    r.w.day = day; r.w.month = month;
    r.w.watched = true;
    r.w.ex = r.w.x; r.w.ez = r.w.z;
    Road k;
    double ms = 0, worst = 0;
    int bus = 0;
    for (int i = 0; i < int(minutes * 1800); ++i) {
        const float a = .9f * sinf(i / 700.f) + (i / 5400 % 2 ? kPi : 0.f);            // slowly to and fro, about every three minutes
        r.w.lx = sinf(a); r.w.lz = cosf(a);
        r.w.hour = float(std::fmod(hour + i * kStep * 20 / 3600., 24.));
        const double t0 = now_ms();
        r.one();
        const double t = now_ms() - t0;
        ms += t;
        if (i > 30) worst = (std::max)(worst, t);
        k.look(r, true);
        for (int j = 0; j < r.t.size(); ++j) bus |= r.t[j].doing != Nothing && r.t[j].route == 9;
    }
    char text[400];
    const double cars = k.sum / k.steps;
    snprintf(text, sizeof text, "%s, %04.1f h: %.1f drivers on the A37 (most %d), %.1f m/s, fastest %.0f km/h, %d overtakings, longest halt %.0f s, %d came", name, hour, cars, k.most, k.moved / M / (k.steps * kStep) / (std::max)(cars, .01),
             k.fastest / M * 3.6f, k.overtakes, k.stuck, k.born);
    must(cars >= least && cars <= top_ && k.stuck < 100, text);
    snprintf(text, sizeof text, "    nothing comes (%d) or goes (%d) in sight; %d pairs touched, %.2f m at %.0f %.0f; a wheel at most %.2f m off the ground (in the yards %.2f), %.2f %% of %.0f looks over .1", k.popped, k.vanished, int(k.pairs.size()), k.deepest / M, k.dx / kBlock,
             k.dz / kBlock, k.lift / M, k.yard / M, 100 * k.far_off / (std::max)(k.wheels, 1.), k.wheels);
    must(!k.popped && !k.vanished && k.deepest < .3f * M && k.lift < .16f * M, text);
    if (getenv("LOUD")) { printf("    kinds:"); for (int q = 0; q < Kinds; ++q) printf(" %d", k.kinds[q]); printf("; %.3f ms, worst %.2f, broken down at once %d, stands %.1f, horns %d\n", ms / k.steps, worst, k.trouble, k.stands / k.steps, k.horns); }
}

// Behind the tractor and the milk float: some get past, nobody meets anybody doing so.
void slow_ones(float minutes) {
    int passed = 0, tried = 0, met = 0, abreast = 0;
    float behind = 0, crawl = 0;
    for (int day = 0; day < 3; ++day) {
        Rig r(84 + kLevelX, 300 + kLevelZ, day == 2 ? 5.6f : 10.5f + 3 * day, 300);
        if (!r.net.ends.n) return;
        r.w.watched = false;
        Road k;
        std::vector<uint32_t> out(size_t(r.t.size()), 0);
        for (int i = 0; i < int(minutes * 1800); ++i) {
            r.one();
        if (getenv("TWO")) {                                // TWO=id,id,from,to: what those two do
            int a = 0, c = 0; float ta = 0, tb = 0;
            sscanf(getenv("TWO"), "%d,%d,%f,%f", &a, &c, &ta, &tb);
            if (r.t.stats().driving && i * kStep >= ta && i * kStep <= tb && i % 10 == 0) for (int q = 0; q < r.t.size(); ++q) if (r.t[q].doing != Nothing && (int(r.t[q].id) == a || int(r.t[q].id) == c)) { char line[600]; r.t.explain(q, line, sizeof line); printf("  %.1f %s\n", i * kStep, line); }
        }
            k.look(r, false);
            for (int a = 0; a < r.t.size(); ++a) {
                const Vehicle& c = r.t[a];
                if (c.doing != Driving || !(r.net.lanes[c.lane].flags & Country)) continue;
                if (c.kind == Tractor || c.kind == MilkFloat) {
                    crawl += kStep;
                    for (int b = 0; b < r.t.size(); ++b) if (r.t[b].whom == a && r.t[b].doing == Driving) behind += kStep;
                }
                // Over the middle of the road, and somebody comes.
                const Lane& l = r.net.lanes[c.lane];
                if (l.kind != ::trmod::traffic::Road || l.facing < 0 || l.flags & Yard) continue;
                float side = 0;
                const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side);
                const bool over = side < -.85f * kBlock;
                if (over && out[size_t(a)] != c.id) { ++tried; out[size_t(a)] = c.id; }
                if (!over) { if (out[size_t(a)] == c.id && fabsf(side) < .3f * kBlock) out[size_t(a)] = 0; continue; }
                const float here = r.net.lanes[l.facing].length * (1 - s / l.length);
                for (int b = 0; b < r.t.size(); ++b) {
                    const Vehicle& u = r.t[b];
                    if (u.doing != Driving || int(u.lane) != l.facing) continue;
                    float o = 0;
                    const float d = here - r.net.nearest(u.lane, u.now.x, u.now.z, o);
                    // The road is broad enough for three abreast; it is a fright all the same.
                    abreast += d > 0 && d < (c.speed + u.speed) * kStep;
                }
            }
        }
        passed += k.overtakes;
        met += int(k.pairs.size());
        if (getenv("LOUD")) { printf("    kinds:"); for (int q = 0; q < Kinds; ++q) printf(" %d", k.kinds[q]); printf("; %d past, %.1f out\n", k.overtakes, k.sum / k.steps); }
    }
    char text[300];
    snprintf(text, sizeof text, "slow ones: under way %.0f s, others behind them %.0f s in all; %d pulled out, %d past, %d touched, %d with somebody oncoming abreast", crawl, behind, tried, passed, met, abreast);
    must(crawl > 60 && passed > 0 && !met && abreast <= tried / 5 + 1, text);
}

// She comes while it stands at one of its ends: it is there, and it goes when it is written, not when she comes.
void nine_waits() {
    static const float when[][3] = {{0, 7.8f, 8}, {0, 9.8f, 10}, {0, 13.95f, 14}, {1, 10.6f, 11}, {1, 16.4f, 17}, {1, 18.9f, 19}};       // gate or station, she comes, it leaves
    int there = 0, right = 0, behind = 0;
    float worst = 0;
    for (const auto& q : when) {
        Rig r(q[0] ? 252.f : 83 + kLevelX, q[0] ? 380.f : 88 + kLevelZ, q[1], 300);
        if (!r.net.times.n) { must(false, "no timetable in this city file"); return; }
        const int route = r.net.times[0].route;
        bool found = false;
        float left = -1;
        for (int i = 0; left < 0 && q[1] * 60 + i * kStep / 3 < q[2] * 60 + 20; ++i) {
            const float minute = q[1] * 60 + i * kStep * 20 / 60;
            r.w.hour = minute / 60;
            r.one();
            int wait = 0;                                   // in the turning place there is no way round it
            for (int k = 0; k < r.t.size(); ++k) wait += !q[0] && r.t[k].doing == Driving && r.t[k].route < 0 && r.t[k].speed < .3f * M && hypotf(r.t[k].now.x - r.w.x, r.t[k].now.z - r.w.z) < 9 * kBlock;
            behind = (std::max)(behind, wait);
            for (int k = 0; k < r.t.size(); ++k) { const Bus b = r.t.bus(k); found |= b.there && b.route == route && b.stands && b.end && minute < q[2] * 60; }
            for (const Event& e : r.t.events()) if (e.what == DoorsShut && r.t.bus(e.slot).route == route && hypotf(e.x - r.w.x, e.z - r.w.z) < 12 * kBlock) left = minute;
        }
        there += found;
        right += left > q[2] * 60 - 1 && left < q[2] * 60 + 6;
        worst = (std::max)(worst, left < 0 ? 99.f : fabsf(left - q[2] * 60));
        if (getenv("LOUD")) printf("  she comes at %05.2f h: %s, leaves at %02d:%02d for %02.0f:00\n", q[1], found ? "it stands there" : "no bus", int(left) / 60, int(left) % 60, q[2]);
    }
    char text[200];
    snprintf(text, sizeof text, "number 9, found at its ends: standing there %d times of 6, away when it is written %d times, at most %.0f min beside it; at most %d cars waited behind it at the gate", there, right, worst, behind);
    must(there == 6 && right == 6 && behind <= 1, text);
}

// She sleeps, or skips the drive: the clock leaps, and the next bus comes and goes by the book all the same. And there is room to set her car down.
// Whoever is put on the road can still pull up behind the one before him, and the one behind him need not stand on his brakes.
void put_down() {
    {   // the camera beside a bus: before its side, over its roof, and free if she is in it
        const Pose at = {5000, 100, 7000, .6f, 0, 0, 0};
        const auto spot = [&](float right, float up, float ahead, float* o) { o[0] = at.x + right * cosf(at.yaw) + ahead * sinf(at.yaw); o[1] = at.y + up; o[2] = at.z - right * sinf(at.yaw) + ahead * cosf(at.yaw); };
        const float half = shape(BusK).half;
        float her[3], eye[3], over[3], away[3], in[3], back[3];
        spot(half + 600, 700, 300, her); spot(-half - 1200, 900, 300, eye); spot(half + 200, 5.2f * M, 300, over); spot(half + 2600, 900, 300, away); spot(0, 700, 0, in); spot(-half - 900, 5.2f * M, 300, back);
        const float k = before_side(BusK, at, her, eye), side = (half + 600) - k * (2 * half + 1800);
        must(fabsf(side - half) < 1 && before_side(BusK, at, her, away) == 1 && before_side(BusK, at, in, eye) == 1 && before_side(BusK, at, over, back) == 1, "the camera stops before the side of a bus, not over its roof, not on her own side, and not when she is in it");
    }
    int came = 0, hard = 0, close = 0, struck = 0;
    float most = 0;
    static const float at[][3] = {{233, 452, 8.4f}, {212, 230, 17.2f}, {118, 330, 8.8f}, {83 + kLevelX, 88 + kLevelZ, 17.4f}};
    for (const auto& q : at) {
        Rig r(q[0], q[1], q[2], 260);
        r.w.watched = true; r.w.ex = r.w.x; r.w.ez = r.w.z;
        std::vector<uint32_t> was(size_t(r.t.size()), 0);
        std::vector<int> young(size_t(r.t.size()), 0);
        const int minutes = getenv("LONG") ? 30 : 8;
        for (int i = 0; i < minutes * 1800; ++i) {
            r.one();
            for (int k = 0; k < r.t.size(); ++k) {
                const auto& c = r.t[k];
                const uint32_t id = c.doing == Nothing ? 0 : c.id;
                if (young[size_t(k)] && id && i % 3 == 0) for (int j = 0; j < r.t.size(); ++j) {        // does anybody run into it in its first four seconds
                    const auto& u = r.t[j];
                    if (j == k || u.doing == Nothing || u.doing == Parked || hypotf(u.now.x - c.now.x, u.now.z - c.now.z) > 14 * M || overlap(box_of(u), box_of(c)) < .1f * M) continue;
                    ++struck;
                    if (getenv("LOUD")) printf("  %d min: #%u (kind %d, lane %d) has just come, #%u (kind %d, lane %d) touches it\n", i / 1800, c.id, c.kind, c.lane, u.id, u.kind, u.lane);
                    young[size_t(k)] = 1;
                    break;
                }
                if (young[size_t(k)]) --young[size_t(k)];
                if (i > 30 && id && id != was[size_t(k)] && c.doing == Driving) {
                    ++came;
                    young[size_t(k)] = 120;
                    uint32_t lane = c.lane;
                    float side = 0;
                    const float s = r.net.nearest(lane, c.now.x, c.now.z, side);
                    for (int j = 0; j < r.t.size(); ++j) {
                        const auto& u = r.t[j];
                        if (j == k || u.doing != Driving || u.lane != lane) continue;
                        const float d = r.net.nearest(lane, u.now.x, u.now.z, side) - s, faster = d > 0 ? c.speed - u.speed : u.speed - c.speed;
                        const auto reach = [](int front, int back) { return shape(front).front + shape(back).base + shape(back).rear; };
                        const float gap = fabsf(d) - (d > 0 ? reach(c.kind, u.kind) : reach(u.kind, c.kind));
                        if (faster <= 0) continue;
                        const float a = faster * faster / (2 * (std::max)(gap, .5f * M)) / M;
                        most = (std::max)(most, a);
                        hard += a > 3;
                        close += a > 3 && d > 0;
                        if (a > 3 && getenv("LOUD")) printf("  #%u at %.1f m/s, #%u at %.1f, %.1f m %s him: %.1f m/s2\n", c.id, c.speed / M, u.id, u.speed / M, gap / M, d > 0 ? "before" : "behind", a);
                    }
                }
                was[size_t(k)] = id;
            }
        }
    }
    char text[200];
    snprintf(text, sizeof text, "%d were put on the road: %d times somebody had to brake harder than 3 m/s2 for it (%d of them the new one), at most %.1f; %d were touched in their first four seconds", came, hard, close, most, struck);
    must(came > 200 && !hard && !struck, text);
}
// The story's stalled car: it stands clear of the lane, nobody gets rid of it or drives into it, and it goes on when it is told to.
void stalled() {
    Rig r(100 + kLevelX, 250 + kLevelZ, 17.4f, 300);
    r.w.watched = true; r.w.ex = r.w.x; r.w.ez = r.w.z;
    r.go(5);
    must(r.t.stall(Hatch, 0, 0x2040A0, (84.3f + kLevelX) * kBlock, (302 + kLevelZ) * kBlock) < 0, "not before her eyes");
    r.w.lz = -1;
    r.go(1);
    const int slot = r.t.stall(Hatch, 0, 0x2040A0, (84.3f + kLevelX) * kBlock, (302 + kLevelZ) * kBlock);
    must(slot >= 0, "the story's car is put on the verge");
    if (slot < 0) return;
    const uint32_t id = r.t[slot].id;
    const auto at = r.t[slot].now;
    float side = 0;
    const float s = r.net.nearest(r.t[slot].lane, at.x, at.z, side);
    std::vector<Sign> signs;
    r.go(1);
    r.t.signs(signs);
    char text[260];
    snprintf(text, sizeof text, "it stands at %.0f %.0f %.0f, yaw %.3f: %.1f m left of its lane's middle, %d triangle", at.x - kLevelX * kBlock, 2560 - at.y, at.z - kLevelZ * kBlock, at.yaw, side / M, int(signs.size()));
    must(side > 1.5f * M && signs.size() == 1 && r.t.troubled(slot) && s > 0, text);
    int touched = 0;
    for (int i = 0; i < 300 * 30; ++i) {
        r.one();
        if (i % 5 == 0) for (int j = 0; j < r.t.size(); ++j) if (j != slot && r.t[j].doing != Nothing && hypotf(r.t[j].now.x - at.x, r.t[j].now.z - at.z) < 9 * M) touched += overlap(box_of(r.t[j]), box_of(r.t[slot])) > .05f * M;
    }
    must(r.t[slot].id == id && hypotf(r.t[slot].now.x - at.x, r.t[slot].now.z - at.z) < 1 && !touched, "five minutes later it is still there, and nobody has touched it");
    r.t.crank(slot, true);
    r.go(2);
    r.t.signs(signs);
    must(signs.empty() && r.t.troubled(slot) && !(r.t[slot].lamps & (LeftLamp | RightLamp)), "it runs: triangle and hazard lamps are gone, and it waits");
    must(r.t.restart(slot), "it is told to go");
    int hoots = 0;
    float gone = 0;
    for (int i = 0; i < 60 * 30 && r.t[slot].id == id; ++i) {
        r.one();
        for (const Event& e : r.t.events()) hoots += e.what == Horn && e.slot == slot;
        gone = (std::max)(gone, hypotf(r.t[slot].now.x - at.x, r.t[slot].now.z - at.z));
    }
    snprintf(text, sizeof text, "a minute later it is %.0f m away, after %d hoots", gone / M, hoots);
    must(gone > 60 * M && hoots >= 2, text);
}
void leaps() {
    static const float when[][4] = {{8.3f, 9.1f, 10}, {8.4f, 11.2f, 12}, {23.f, 7.2f, 8}, {11, 9.77f, 10, 2}, {11, 11, 12, 1}};       // from, to, the next one from the gate; 1: the light's hour is held, the buses go on; 2: she is at home when it leaps, and goes to the gate
    int right = 0, popped = 0, stops = 0;
    float worst = 0, off = 0;
    for (const auto& q : when) {
        Rig r(83 + kLevelX, 88 + kLevelZ, q[0], 300);
        if (!r.net.times.n) { must(false, "no timetable in this city file"); return; }
        r.w.watched = true; r.w.ex = r.w.x; r.w.ez = r.w.z;
        const int route = r.net.times[0].route;
        float left = -1;
        std::vector<uint32_t> was(size_t(r.t.size()), 0);
        std::vector<int> halted(size_t(r.t.size()), -1);
        for (int i = 0; i < 20 * 30; ++i) { if (q[3] != 1) r.w.hour = std::fmod(q[0] + i * kStep / 180, 24.f); r.one(); }
        for (int i = 0; left < 0 && q[1] * 60 + i * kStep / 3 < q[2] * 60 + 20; ++i) {
            for (int k = 0; k < r.t.size(); ++k) was[size_t(k)] = r.t[k].doing == Nothing ? 0 : r.t[k].id;
            const float minute = q[1] * 60 + i * kStep / 3;
            if (q[3] == 1) r.w.minute = minute; else r.w.hour = minute / 60;
            if (q[3] == 2) { const bool home = i < 60; r.w.ex = r.w.x = ((home ? 60 : 83) + kLevelX) * kBlock; r.w.ez = r.w.z = ((home ? 40 : 88) + kLevelZ) * kBlock; }
            r.one();
            for (int k = 0; k < r.t.size(); ++k)            // not before her eyes
                popped += r.t[k].doing != Nothing && r.t[k].id != was[size_t(k)] && r.t.bus(k).route == route && hypotf(r.t[k].now.x - r.w.x, r.t[k].now.z - r.w.z) < 12 * kBlock;
            for (int k = 0; k < r.t.size(); ++k) {          // and on the way: at the stops it is at when it should be, not where the leap found it
                const Bus b = r.t.bus(k);
                if (!b.there || b.route != route || !b.stands || b.end || halted[size_t(k)] == b.stop) { if (!b.stands) halted[size_t(k)] = -1; continue; }
                halted[size_t(k)] = b.stop;
                float least = 1e9f;
                for (int trip = 0; trip < 30; ++trip) { const float t = r.t.due(route, b.leg, b.stop, trip); if (t >= 0 && fabsf(minute - t) < fabsf(least)) least = minute - t; }
                if (least > 1e8f) continue;
                ++stops;
                if (q[3] != 1) off = (std::max)(off, fabsf(least));       // (there it begins near a stop and has to wait for its minute)
                if (getenv("LOUD")) printf("    %02d:%02d slot %d at stop %d leg %d, %+.0f min\n", int(minute) / 60, int(minute) % 60, k, b.stop, b.leg, least);
            }
            for (const Event& e : r.t.events()) if (e.what == DoorsShut && r.t.bus(e.slot).route == route && hypotf(e.x - r.w.x, e.z - r.w.z) < 12 * kBlock) left = minute;
        }
        right += left > q[2] * 60 - 1 && left < q[2] * 60 + 8;
        worst = (std::max)(worst, left < 0 ? 999.f : fabsf(left - q[2] * 60));
        if (getenv("LOUD")) printf("  from %04.1f h to %04.1f h: the next leaves at %02d:%02d for %02.0f:00\n", q[0], q[1], int(left) / 60, int(left) % 60, q[2]);
    }
    char text[240];
    snprintf(text, sizeof text, "the clock leaps %d times: the next number 9 went by the book %d times, at most %.0f min beside it; at %d stops on the way at most %.0f; %d put down before her", int(std::size(when)), right, worst, stops, off, popped);
    must(right == int(std::size(when)) && stops >= 3 && off < 15 && !popped, text);
    {   // room
        Rig r(89.5f + kLevelX, 110 + kLevelZ, 16.5f, 300);
        r.w.watched = true; r.w.ex = r.w.x; r.w.ez = r.w.z;
        int gone = 0, left = 0, came = 0, tries = 0;
        for (int i = 0; i < 6 * 1800; ++i) {
            r.one();
            if (i % 600 != 599) continue;
            ++tries;
            gone += r.t.make_room(r.w.x, r.w.z, 12 * kBlock);
            for (int k = 0; k < r.t.size(); ++k) left += r.t[k].doing != Nothing && hypotf(r.t[k].now.x - r.w.x, r.t[k].now.z - r.w.z) < 12 * kBlock;
            for (int s = 0; s < 15; ++s, ++i) { r.one(); }
            for (int k = 0; k < r.t.size(); ++k) came += r.t[k].doing != Nothing && hypotf(r.t[k].now.x - r.w.x, r.t[k].now.z - r.w.z) < 6 * kBlock;
        }
        snprintf(text, sizeof text, "room made %d times on the A37 near the gate: %d sent away, %d left there, %d there again within half a second", tries, gone, left, came);
        must(gone > 0 && !left && !came, text);
    }
}

// The number 9 by its timetable. where: 0 she stands at the gate, 1 at the station, 2 she rides in it from end to end.
void nine(int where, float from, float hours) {
    Rig r(where == 1 ? 252.f : 83 + kLevelX, where == 1 ? 380.f : 88 + kLevelZ, from, 300);
    if (!r.net.times.n) { must(false, "no timetable in this city file"); return; }
    const int route = r.net.times[0].route;
    int opened = 0, late = 0, early = 0, popped = 0, garage = 0;
    float worst = 0, mean = 0, first_run[2] = {}, start = -1;
    int leg_was = -1, aboard = -1, hops = 0;
    uint32_t id = 0;
    std::vector<Bus> stood_at(size_t(r.t.size()));
    std::vector<float> open_at(size_t(r.t.size()), -1.f);
    float waits = 0, waited = 0;
    int halts = 0;
    for (int i = 0; i < int(hours * 3600 / 20 * 30); ++i) {
        const float minute = from * 60 + i * kStep * 20 / 60;
        r.w.hour = std::fmod(minute / 60, 24.f);
        if (aboard >= 0) {
            r.w.x = r.t[aboard].now.x; r.w.z = r.t[aboard].now.z;
            r.t.aboard(aboard, true);
        }
        r.one();
        if (aboard >= 0 && (r.t[aboard].id != id || r.t[aboard].doing == Nothing)) { ++popped; aboard = -1; }
        if (aboard >= 0 && getenv("RIDE") && i % 90 == 0 && r.t[aboard].speed < 1 * M) {        // what holds it up
            char line[600];
            r.t.explain(aboard, line, sizeof line);
            printf("  RIDE %02d:%02d at %.0f %.0f %s\n", int(minute) / 60 % 24, int(minute) % 60, r.t[aboard].now.x / kBlock, r.t[aboard].now.z / kBlock, line);
            int on = r.t[aboard].whom;                      // and whom that one waits for, and so on
            if (const char* q = getenv("LANES")) for (int j = 0; j < r.t.size(); ++j) if (r.t[j].doing != Nothing) { char want_[16]; snprintf(want_, sizeof want_, ",%d,", int(r.t[j].lane)); if (strstr(q, want_)) { r.t.explain(j, line, sizeof line); printf("       ON %s\n", line); } }
            for (int k = 0; k < 6 && on >= 0 && on < r.t.size(); ++k) { r.t.explain(on, line, sizeof line); printf("       %d %s\n", k, line); const int next = r.t[on].whom; if (next == on) break; on = next; }
        }
        for (int k = 0; k < r.t.size(); ++k) {
            const Bus b = r.t.bus(k);
            if (!b.there || b.route != route) continue;
            if (where == 2 && aboard < 0) { aboard = k; id = r.t[k].id; }
            if (k == aboard) {
                if (b.leg != leg_was) { ++hops; if (leg_was >= 0 && start >= 0) first_run[leg_was] = (std::max)(first_run[leg_was], minute - start); start = -1; leg_was = b.leg; }
                if (start < 0 && !b.stands) start = minute;
            }
        }
        for (const Event& e : r.t.events()) {
            if (e.what == DoorsOpen) {
                const Bus b = stood_at[size_t(e.slot)] = r.t.bus(e.slot);
                open_at[size_t(e.slot)] = minute;
                if (getenv("LOUD") && b.route == route && !b.last && b.next < 0) printf("  %02d:%02d slot %d ends its leg %d\n", int(minute) / 60 % 24, int(minute) % 60, e.slot, b.leg);
            }
            if (e.what != DoorsShut) continue;
            const Bus b = stood_at[size_t(e.slot)];
            if (b.route != route) continue;
            const int stop = b.stop;
            if (stop < 0) continue;
            float least = 1e9f;
            for (int leg = 0; leg < 2; ++leg) for (int trip = 0; trip < 30; ++trip) {
                const Route& q = r.net.routes[uint32_t(route)];
                for (int j = 0; j < q.nstops[leg]; ++j) if (int(r.net.chains[q.stops[leg] + uint32_t(j)]) == stop && leg == b.leg) {
                    const bool end = j + 1 == q.nstops[leg];
                    float t = r.t.due(route, end ? leg ^ 1 : leg, stop, trip);
                    if (t >= 0 && fabsf(minute - t) < fabsf(least)) least = minute - t;
                }
            }
            if (least > 1e8f) continue;
            if (b.end && least > r.net.times[0].every * .4f) { ++garage; continue; }          // no trip is left for it today: it goes home, empty
            ++opened;
            mean += least;
            worst = (std::max)(worst, least);
            const float sat = b.end || b.next < 0 || open_at[size_t(e.slot)] < 0 ? 0.f : (minute - open_at[size_t(e.slot)]) * 3;       // seconds she would sit there
            if (sat > 0) { ++halts; waits += sat; waited = (std::max)(waited, sat); }
            if (getenv("LOUD") && sat > 0) printf("    stood %.0f s\n", sat);
            late += least > 12; early += least < -3;
            if (getenv("LOUD")) printf("  %02d:%02d slot %d leaves stop %d leg %d %+.1f min\n", int(minute) / 60 % 24, int(minute) % 60, e.slot, stop, b.leg, least);
        }
    }
    static const char* names[] = {"at the gate", "at the station", "riding in it"};
    char text[300];
    snprintf(text, sizeof text, "number 9, %s: %d departures seen, %.0f min late on average, %.0f at worst, %d early, %d more than twelve late; %d went home for the day", names[where], opened, opened ? mean / opened : 0.f, worst, early, late, garage);
    must(opened >= 3 && !early && late <= opened / 5 + 1 && !popped, text);
    if (halts) printf("      at %d stops on the way it stood %.0f s on average, %.0f at most\n", halts, waits / halts, waited);
    if (where == 2) {
        snprintf(text, sizeof text, "    she rode %d legs without a break; under way %.0f minutes out, %.0f back", hops, first_run[0], first_run[1]);
        must(hops >= 3, text);
    }
}

// Days of the town's own time (three real minutes an hour), people and all, while she goes about in it and out to the gate.
void days(float many) {
    static const float way[][2] = {{215, 270}, {245, 236}, {252, 380}, {199, 297}, {110, 292}, {58, 251}, {178, 60}, {209, 40}, {202.6f, -30}, {216, -140}, {270, -300}, {268, -396},
                                   {250, -330}, {209, -250}, {291, -150}, {204, -60}, {205, 95}, {290, 187}, {320, 110}, {322, 360}, {420, 420}, {200, 420}};
    Rig r(way[0][0], way[0][1], 6, 300, true);
    r.t.start(r.net, [] { Settings s; s.standing = 0; return s; }());                      // as in the game: the kerbs are parking.py's
    Watch k;
    Road road;
    const int n = int(many * 24 * 180 * 30);
    std::vector<float> still(size_t(r.t.size()), 0.f);
    std::vector<uint32_t> ids(size_t(r.t.size()), 0), missed(size_t(r.t.size()), 0);
    std::vector<uint16_t> lane(size_t(r.t.size()), 0);
    std::vector<float> red_for(size_t(r.net.joints.n) * 5, 0.f);
    int red = 0, just = 0, amber = 0, turns = 0, near_ = 0, jams = 0, jam_minutes = 0, stuck = 0, at = 1, broken = 0, last_broken = 0, hour_was = -1;
    float longest = 0, jam = 0, worst_jam = 0;
    double cars_ms = 0, cars_worst = 0, over = 0, driving = 0;
    for (int i = 0; i < n; ++i) {
        const float hour = float(std::fmod(6 + i * kStep * 20 / 3600., 24.));
        r.w.hour = r.v.hour = hour;
        r.w.day = r.v.day = int(1 + (6 + i * kStep * 20 / 3600.) / 24) % 7;
        const float dx = way[at][0] * kBlock - r.w.x, dz = way[at][1] * kBlock - r.w.z, d = hypotf(dx, dz), v = 8 * M * kStep;
        if (d < 2 * v) at = (at + 1) % int(sizeof way / sizeof *way);
        else { r.w.x += dx / d * v; r.w.z += dz / d * v; r.v.x = r.w.x; r.v.z = r.w.z; r.w.lx = dx / d; r.w.lz = dz / d; }
        r.w.watched = true;
        r.w.ex = r.w.x; r.w.ez = r.w.z;
        const double t0 = now_ms();
        r.t.step(r.w);
        const double t1 = now_ms() - t0;
        if (getenv("TRACE")) {
            int id = 0;
            float ta = 0, tb = 0;
            sscanf(getenv("TRACE"), "%d,%f,%f", &id, &ta, &tb);
            if (getenv("TRACE2") && i * kStep >= ta && i * kStep <= tb && i % 3 == 0) for (int j = 0; j < r.t.size(); ++j) if (r.t[j].doing != Nothing && int(r.t[j].id) == atoi(getenv("TRACE2"))) { char other[600]; r.t.explain(j, other, sizeof other); printf("  U %.1f %s\n", i * kStep, other); }
            if (i * kStep >= ta && i * kStep <= tb && i % 6 == 0) for (int j = 0; j < r.t.size(); ++j) if (r.t[j].doing != Nothing && int(r.t[j].id) == id) {
                char line[600];
                r.t.explain(j, line, sizeof line);
                const Lane& l = r.net.lanes[r.t[j].lane];
                const Lane& q = r.net.lanes[r.net.links[l.next]];
                const int xi = getenv("XI") ? atoi(getenv("XI")) : 0;
                if (q.control == Signal) { const Lamps& b = r.net.lamps[size_t(q.joint)]; printf("  T   joint %d his stage %d; now %d next %d part %d calls %x people %d walk %d t %.0f quiet %.1f pressed %.0f\n", q.joint, q.stage, b.stage, b.next, b.part, b.calls, b.people, b.walk, b.t, b.quiet, b.pressed); }
                printf("  T %.1f aspect %d on %08x waits %d %s\n", i * kStep, q.control == Signal ? int(r.net.aspect(q.joint, q.stage)) : -1, r.net.cross[size_t(xi)].on, r.net.cross[size_t(xi)].waiting, line);
            }
        }
        cars_ms += t1; cars_worst = (std::max)(cars_worst, t1); over += t1 > .6;
        if (getenv("SLOW") && t1 > atof(getenv("SLOW"))) printf("  SLOW %d %.2f ms, %d driving, %d in the country\n", i, t1, r.t.stats().driving, r.t.stats().country);
        r.p.step(r.v, r.t);                                 // also while she is far away: whoever was on a crossing goes over it
        for (uint32_t j = 0; j < r.net.joints.n; ++j) if (r.net.joints[j].kind == Lights) for (int g = 0; g < r.net.joints[j].stages; ++g) { float& f = red_for[size_t(j) * 5 + size_t(g)]; f = r.net.aspect(int(j), g) == Red ? f + kStep : 0; }
        ++k.steps;
        if (i % 3 == 0) k.cars(r.net, r.t, getenv("LOUD") != nullptr);
        int slow = 0;
        for (int j = 0; j < r.t.size(); ++j) {
            const Vehicle& c = r.t[j];
            const size_t q = size_t(j);
            if (c.doing == Nothing) { ids[q] = 0; continue; }
            if (ids[q] != c.id) { ids[q] = c.id; lane[q] = c.lane; still[q] = 0; }
            driving += c.doing == Driving;
            if (lane[q] != c.lane) {
                const Lane& l = r.net.lanes[c.lane];
                if (l.kind == Turn && l.control == Signal && !(c.lamps & BlueLamp)) {
                    ++turns;
                    const Aspect a = r.net.aspect(l.joint, l.stage);
                    // It is the bumper that counts: was it red already when that went over?
                    const float since = red_for[size_t(l.joint) * 5 + l.stage] - shape(c.kind).front / (std::max)(c.speed, .6f * M);
                    const bool late = a == Red && since > .15f;
                    just += late && since < 1.f;            // (at amber he could not stop any more, and then braked for somebody on a crossing before the line)
                    red += late; amber += a == Amber || a == Red && !late;
                    if (late && getenv("LOUD")) { char line[600]; r.t.explain(j, line, sizeof line); printf("  %.0f s red at %.1f %.1f: %s\n", i * kStep, c.now.x / kBlock, c.now.z / kBlock, line); }
                }
                lane[q] = c.lane;
            }
            const float was = still[q];
            still[q] = c.doing == Driving && fabsf(c.speed) < .3f * M ? still[q] + kStep : 0.f;
            longest = (std::max)(longest, still[q]);
            slow += still[q] > 90;
            if (was < 240 && still[q] >= 240) {
                ++stuck;
                if (getenv("LOUD")) {
                    char line[600];
                    r.t.explain(j, line, sizeof line);
                    printf("  %.0f s, %04.1f h stuck at %.1f %.1f: %s\n", i * kStep, hour, c.now.x / kBlock, c.now.z / kBlock, line);
                    if (c.why == People) {
                        const CrossBoard& b = r.net.cross[size_t(c.whom)];
                        printf("        crossing %d kind %d on %08x waits %d held %.0f relief %.1f asks %.0f\n", c.whom, r.net.crossings[c.whom].kind, b.on, b.waiting, b.held, b.relief, b.asks);
                        char key[40];
                        snprintf(key, sizeof key, "over %d", c.whom);
                        for (int m = 0; m < r.p.size(); ++m) if (r.p[m].doing != walkers::Away) { r.p.explain(m, line, sizeof line); const char* found = strstr(line, key); if (found && !(found[strlen(key)] >= 48 && found[strlen(key)] <= 57)) printf("        %s\n", line); }
                    }
                    for (int z = c.whom, e = 0; e < 5 && z >= 0 && c.why != People && r.t[z].doing != Nothing; ++e) { r.t.explain(z, line, sizeof line); printf("        behind (%.1f %.1f) %s\n", r.t[z].now.x / kBlock, r.t[z].now.z / kBlock, line); if (r.t[z].why == People) break; z = r.t[z].whom; }
                }
            }
            if (c.speed > 3 * M && r.w.z > -45 * kBlock && i % 2 == 0) {        // somebody on foot a hand's breadth from a moving car
                const Shape& b = shape(c.kind);
                const float hx = sinf(c.now.yaw), hz = cosf(c.now.yaw), front = b.base * .5f + b.front;
                for (int m = 0; m < r.p.size(); ++m) {
                    const walkers::Walker& w = r.p[m];
                    if (w.doing == walkers::Away || w.doing == walkers::Board) continue;
                    const float px = w.now.x - c.now.x, pz = w.now.z - c.now.z;
                    if (px * px + pz * pz > 16 * M * M) continue;
                    const float lon = px * hx + pz * hz, lat = fabsf(px * hz - pz * hx);
                    if (lon < front - .3f * M || lon > front + .35f * c.speed || lat > b.half + .15f * M) continue;
                    if (!(r.net.lies(w.now.x, w.now.z) & 8)) continue;
                    if (missed[q] != w.id + 1) {
                        missed[q] = w.id + 1;
                        ++near_;
                        if (getenv("LOUD")) {
                            char line[600];
                            r.t.explain(j, line, sizeof line); printf("  %.0f s near miss at %.1f %.1f (%.1f ahead, %.1f beside): %s\n", i * kStep, c.now.x / kBlock, c.now.z / kBlock, (lon - front) / M, (lat - b.half) / M, line);
                            r.p.explain(m, line, sizeof line); printf("        him %s\n", line);
                        }
                    }
                }
            }
        }
        jam = slow >= 5 ? jam + kStep : 0;
        jams += slow >= 5 && jam < kStep * 1.5f;
        jam_minutes += slow >= 5;
        worst_jam = (std::max)(worst_jam, jam);
        std::vector<Sign> signs;
        if (i % 30 == 0) { r.t.signs(signs); broken += int(signs.size()) > last_broken; last_broken = int(signs.size()); }
        if (int(hour) != hour_was && getenv("LOUD")) {
            hour_was = int(hour);
            const Stats s = r.t.stats();
            printf("  day %.1f %02d h at %.0f %.0f: %d driving, %d in the country, %d people; so far %d stuck, %d pairs, %d red, %d near\n", i * kStep * 20 / 86400, hour_was, r.w.x / kBlock, r.w.z / kBlock, s.driving, s.country, r.p.stats().out, stuck, k.pairs, red, near_);
        }
    }
    const Stats s = r.t.stats();
    char text[500];
    snprintf(text, sizeof text, "%.1f days of the town: %.0f vehicles under way on average, %.0f km; %d came, %d left, %d dissolved unseen; %d stood four minutes, longest halt %.0f s; %d jams of five and more, %.1f min in all, the longest %.1f",
             many, driving / n, s.travelled / M / 1000, s.born, s.left, s.dissolved, stuck, longest, jams, jam_minutes * kStep / 60, worst_jam / 60);
    must(stuck <= 2 + many * 6 && longest < 600, text);
    snprintf(text, sizeof text, "    %d pairs touched, %.2f m at the deepest (%.0f %.0f); %d of %d went over the line at red (%d at amber); people: %d near misses, %d run over; %d breakdowns; %.3f ms a step, worst %.2f, %.0f above .6", k.pairs, k.deepest / M,
             k.worst_x / kBlock, k.worst_z / kBlock, red, turns, amber, near_, r.p.stats().hit, broken, cars_ms / n, cars_worst, over);
    if (just) printf("      %d of them within a second of the red\n", just);
    must(red - just == 0 && just <= 1 + int(many / 7) && k.deepest < .7f * M && r.p.stats().hit == 0 && cars_ms / n < .6, text);
}

// How they treat her: at a zebra's kerb, in the middle of the road, and with their own car in hers.
void manners() {
    char text[300];
    {   // At the kerb of a zebra, looking over it: somebody stops, and she walks over without a car near her.
        int asked = 0, given = 0;
        float longest = 0, nearest = 1e9f;
        Rig probe(215, 262, 11, 60);
        std::vector<uint32_t> zebras;
        for (uint32_t i = 0; i < probe.net.crossings.n; ++i) if (probe.net.crossings[i].kind == ZebraX && probe.net.crossings[i].count) zebras.push_back(i);
        for (size_t k = 0; k < zebras.size() && asked < 8; k += (std::max)(size_t(1), zebras.size() / 8)) {
            const Crossing& x = probe.net.crossings[zebras[k]];
            Rig r(x.x / kBlock, x.z / kBlock, 11, 260);
            r.go(40);
            Obstacle me{};
            me.half = me.front = me.rear = .25f * M;
            me.person = 1;
            const float nx = -x.dz, nz = x.dx;                                         // to the left
            float at = x.left + .5f * M;
            me.yaw = atan2f(-nx, -nz);
            ++asked;
            float waited = 0;
            bool over = false;
            for (int i = 0; i < 90 * 30 && !over; ++i) {
                me.x = x.x + nx * at; me.z = x.z + nz * at;
                r.w.things = &me; r.w.count = 1;
                r.one();
                // She goes when nobody who moves is within three seconds of her way.
                bool clear = true;
                for (int j = 0; j < r.t.size(); ++j) {
                    const Vehicle& c = r.t[j];
                    if (c.doing != Driving) continue;
                    const float dx = x.x - c.now.x, dz = x.z - c.now.z, on = dx * sinf(c.now.yaw) + dz * cosf(c.now.yaw), off = fabsf(dx * cosf(c.now.yaw) - dz * sinf(c.now.yaw));
                    if (on > 0 && on < c.speed * 3.2f + 2 * M && off < x.left + x.right && c.speed > .5f * M) clear = false;
                    if (at < x.left) nearest = (std::min)(nearest, hypotf(me.x - c.now.x, me.z - c.now.z));
                }
                if (at >= x.left) { waited += kStep; if (clear && waited > 1) at -= 1.6f * M * kStep; }
                else at -= 1.6f * M * kStep;
                over = at < -x.right;
            }
            given += over;
            longest = (std::max)(longest, waited);
        }
        snprintf(text, sizeof text, "zebras: she stood at %d and got over %d, the longest wait %.0f s; no car's middle nearer than %.1f m", asked, given, longest, nearest / M);
        must(asked >= 4 && given == asked && longest < 30 && nearest > 1.6f * M, text);
    }
    {   // She stands in the road for a minute and lets them hoot.
        int horns = 0, loud = 0, drivers = 0;
        for (int trial = 0; trial < 12; ++trial) {
            Rig r(207, 90, 11 + trial * .3f, 200);
            r.go(20 + trial * 3.f);
            int car = -1;
            Obstacle me{};
            me.half = me.front = me.rear = .25f * M;
            me.person = 1;
            for (int i = 0; i < 900 && car < 0; ++i) {
                r.one();
                for (int j = 0; j < r.t.size() && car < 0; ++j) {
                    const Vehicle& c = r.t[j];
                    const Lane& l = r.net.lanes[c.lane];
                    if (c.doing != Driving || c.speed < 6 * M || l.kind != ::trmod::traffic::Road || l.length < 60 * M) continue;
                    float side = 0;
                    uint32_t h = 0;
                    const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side) + 24 * M;
                    if (s > l.length - 12 * M) continue;
                    const Spot q = r.net.at(c.lane, s, h);
                    me.x = q.x; me.z = q.z;
                    car = j;
                }
            }
            if (car < 0) continue;
            ++drivers;
            r.w.things = &me; r.w.count = 1;
            for (int i = 0; i < 60 * 30; ++i) {
                r.one();
                // Whoever tries to go round her finds her before him again.
                for (const Event& e : r.t.events()) if (e.what == Horn && hypotf(e.x - me.x, e.z - me.z) < 14 * M) { ++horns; loud += e.much > .7f; }
            }
        }
        snprintf(text, sizeof text, "she stands in the road for a minute, %d times: %.1f toots a time, %d of them rude", drivers, float(horns) / (std::max)(drivers, 1), loud);
        must(drivers >= 8 && horns > 0 && horns <= drivers * 5 && loud <= horns / 3, text);
    }
    {   // Rammed on the A37: it slides, stands, and its driver goes on. And one whose engine gives up: a triangle, and they go round it.
        Rig r(270, -330, 11, 300);
        if (!r.net.ends.n) return;
        r.go(20);
        const auto pick = [&] {
            for (int j = 0; j < r.t.size(); ++j) {
                const Vehicle& c = r.t[j];
                const Lane& l = r.net.lanes[c.lane];
                if (c.doing != Driving || !(l.flags & Country) || l.kind != ::trmod::traffic::Road || l.rank < 3 || c.route || c.speed < 8 * M) continue;
                float side = 0;
                const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side);
                if (s > 40 * M && s < l.length - 130 * M) return j;
            }
            return -1;
        };
        int hit = -1;
        for (int i = 0; i < 3000 && hit < 0; ++i) { r.one(); hit = pick(); }
        must(hit >= 0, "somebody drives on the A37");
        if (hit < 0) return;
        const uint32_t id = r.t[hit].id;
        const float x = r.t[hit].now.x, z = r.t[hit].now.z;
        r.t.strike(hit, sinf(r.t[hit].now.yaw + .6f) * 9 * M, cosf(r.t[hit].now.yaw + .6f) * 9 * M, 1.2f);
        float slid = 0, on = -1;
        for (int i = 0; i < 120 * 30 && on < 0; ++i) {
            r.one();
            if (r.t[hit].id != id) break;
            if (r.t.dazed(hit)) slid = hypotf(r.t[hit].now.x - x, r.t[hit].now.z - z);
            else if (r.t[hit].speed > 5 * M) on = i * kStep;
        }
        snprintf(text, sizeof text, "rammed: it slides %.1f m and drives on after %.0f s", slid / M, on);
        must(slid > 2 * M && slid < 25 * M && on > 10, text);
        int broke = -1;
        for (int i = 0; i < 9000 && broke < 0; ++i) { r.one(); broke = pick(); if (broke >= 0 && !r.t.fail(broke)) broke = -1; }
        if (broke < 0) { must(false, "nobody to break down"); return; }
        const uint32_t who = r.t[broke].id;
        std::vector<Sign> signs;
        int shown = 0, past = 0, touched = 0;
        float halted = 0, off = 0, again = -1;
        std::vector<uint32_t> seen;
        for (int i = 0; i < 400 * 30 && again < 0; ++i) {
            r.one();
            const Vehicle c = r.t[broke];
            if (c.id != who) break;
            r.t.signs(signs);
            shown += !signs.empty();
            if (c.doing == Serving) {
                halted += kStep;
                float side = 0;
                r.net.nearest(c.lane, c.now.x, c.now.z, side);
                off = side;
                for (int j = 0; j < r.t.size(); ++j) if (j != broke && r.t[j].doing == Driving && r.t[j].lane == c.lane) {
                    float o = 0;
                    const float a = r.net.nearest(c.lane, r.t[j].now.x, r.t[j].now.z, o), b = r.net.nearest(c.lane, c.now.x, c.now.z, o);
                    if (a > b + 5 * M && a < b + 12 * M && std::find(seen.begin(), seen.end(), r.t[j].id) == seen.end()) { seen.push_back(r.t[j].id); ++past; }
                    touched += overlap(box_of(r.t[j]), box_of(c)) > .05f * M;
                }
            } else if (halted > 5 && c.speed > 5 * M) again = i * kStep;
        }
        snprintf(text, sizeof text, "a breakdown: %.1f m off its line for %.0f s, its triangle out for %d s, %d went by, %d touched it, and on it goes", off / M, halted, shown / 30, past, touched);
        must(halted > 60 && shown > 60 * 30 && again > 0 && !touched && off > 2 * M, text);
    }
}

bool out_case(const char* one) {
    if (!strcmp(one, "manners")) { manners(); return true; }
    if (!strcmp(one, "days")) { days(getenv("DAYS") ? float(atof(getenv("DAYS"))) : .5f); return true; }
    if (!strcmp(one, "waits")) { nine_waits(); return true; }
    if (!strcmp(one, "leaps")) { leaps(); return true; }
    if (!strcmp(one, "joint")) {                            // the lights that lane LANE stands before, for MINUTES from HOUR: who waits and which stage is on
        const uint32_t lane = uint32_t(atoi(getenv("LANE")));
        const float from = float(atof(getenv("HOUR")));
        Rig probe(200, 200, 12, 1);
        const Lane& l = probe.net.lanes[lane];
        const Point& p = probe.net.points[l.first + l.count - 1u];
        Rig r(p.x / kBlock, p.z / kBlock, from, 260, true);
        int joint = -1;
        for (uint32_t k = 0; k < l.nnext; ++k) { const Lane& q = r.net.lanes[r.net.links[l.next + k]]; printf("  leads to %d: control %d joint %d stage %d turn %d\n", int(r.net.links[l.next + k]), q.control, q.joint, q.stage, q.turn); if (q.control == Signal) joint = q.joint; }
        if (joint < 0) return true;
        printf("  joint %d has %d stages\n", joint, r.net.joints[uint32_t(joint)].stages);
        int was = -1, part = -1;
        for (int i = 0; i < int(atof(getenv("MINUTES")) * 1800); ++i) {
            r.one();
            const Lamps& q = r.net.lamps[size_t(joint)];
            if ((q.stage != was || q.part != part) && getenv("LOUD")) printf("  %.1f s stage %d part %d next %d calls %d people %d walk %d\n", i * kStep, q.stage, q.part, q.next, q.calls, q.people, q.walk);
            was = q.stage; part = q.part;
            if (getenv("LOUD") && i % 30 == 0) for (int j = 0; j < r.t.size(); ++j) if (r.t[j].doing == Driving && r.t[j].lane == lane) { char s[600]; r.t.explain(j, s, sizeof s); const char* w = strstr(s, "waited "); if (w && atoi(w + 7) > 40) printf("  %.1f s stage %d part %d: %s\n", i * kStep, q.stage, q.part, s); }
            for (int j = 0; j < r.t.size(); ++j) if (r.t[j].doing == Driving && r.t[j].why == AtLights && i % 300 == 0) { char s[600]; r.t.explain(j, s, sizeof s); const char* w = strstr(s, "waited "); if (w && atoi(w + 7) > 60) printf("  %.1f s stage %d calls %d: %s\n", i * kStep, q.stage, q.calls, s); }
        }
        return true;
    }
    if (!strcmp(one, "put")) { put_down(); return true; }
    if (!strcmp(one, "stalled")) { stalled(); return true; }
    if (!strcmp(one, "stops")) {                            // where the number 9 calls, in the level's units, for scripts
        Rig r(83 + kLevelX, 88 + kLevelZ, 11, 10);
        for (const auto& q : r.net.times) for (int k = 0; k < r.net.routes[q.route].nstops[q.leg]; ++k) {
            const uint32_t i = r.net.chains[r.net.routes[q.route].stops[q.leg] + uint32_t(k)];
            const auto& s = r.net.stops[i];
            uint32_t hint = 0;
            const Spot a = r.net.at(s.lane, s.s, hint);
            printf("  leg %d stop %u at %.0f %.0f %.0f, the lane %.0f %.0f, yaw %.0f\n", q.leg, i, s.x - kLevelX * kBlock, 2560 - r.net.height(s.x, s.z), s.z - kLevelZ * kBlock, a.x - kLevelX * kBlock, a.z - kLevelZ * kBlock, a.yaw * 57.29578f);
        }
        return true;
    }
    if (!strcmp(one, "nine")) { nine_waits(); nine(2, 7.9f, 7.f); nine(0, 8.f, 6.f); nine(1, 15.f, 6.f); return true; }
    if (!strcmp(one, "slow")) { slow_ones(getenv("MIN") ? float(atof(getenv("MIN"))) : 15.f); return true; }
    if (!strcmp(one, "road1")) on_the_road("at the gate", 88, 92, 8.2f, 3, 5, 10, 5, 14);
    else if (!strcmp(one, "road2")) on_the_road("by the orchard", 30, 248, 8.2f, 3, 5, 10, 5, 14);
    else if (!strcmp(one, "road3")) on_the_road("on the crest", 38, 420, 17.3f, 3, 5, 10, 5, 14);
    else if (!strcmp(one, "road4")) on_the_road("August Sunday", 80, 170, 13, 0, 7, 10, 5, 16);
    else return false;
    return true;
}
void out_cases(bool quick) {
    const float m = quick ? 4.f : 15.f;
    on_the_road("at the gate", 88, 92, 8.2f, 3, 5, m, 5, 14);
    on_the_road("by the orchard", 30, 248, 12, 3, 5, m, 3, 10);
    on_the_road("on the crest", 38, 420, 17.3f, 3, 5, m, 5, 14);
    on_the_road("August Sunday by the coast lane", 80, 170, 13, 0, 7, m, 5, 16);
    manners();
    slow_ones(quick ? 6.f : 20.f);
    days(quick ? .1f : 1.f);
    nine_waits();
    leaps();
    put_down();
    stalled();
    nine(2, 7.9f, quick ? 7.f : 12.f);
    nine(0, 8.f, quick ? 5.f : 14.f);
    nine(1, 15.f, quick ? 5.f : 8.f);
    on_the_road("in the small hours", 88, 120, 2.5f, 3, 1, m, 0, 2);
}
