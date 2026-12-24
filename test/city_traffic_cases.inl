// The checks of city_traffic_test.cpp. Included there, inside nothing.
namespace {
struct Rig {                                // a city of one's own
    Net net;
    Traffic t;
    walkers::Walkers p;
    Scene w;
    walkers::Scene v;
    bool people = false;
    Rig(float u, float z, float hour, int most, bool with_people = false, float flow = 1) {
        std::string why;
        net.land = land.h.empty() ? nullptr : &land;
        net.bind(file, why);
        w.x = v.x = u * kBlock;
        w.z = v.z = z * kBlock;
        w.hour = v.hour = hour;
        Settings s;
        s.most = most;
        s.flow = flow;
        t.start(net, s);
        people = with_people;
        if (people) p.start(net);
    }
    void go(float seconds) {
        for (int i = 0; i < int(seconds * 30); ++i) one();
    }
    void one() {
        t.step(w);
        if (people) p.step(v, t);
    }
};
float apart(const walkers::Pose& a, const walkers::Pose& b) { return hypotf(a.x - b.x, a.z - b.z); }

void files() {
    std::string why;
    Net net;
    must(net.bind(file, why), "the net binds");
    // Every kind of wrong number is refused, not used.
    city::File bad = file;
    size_t n = 0;
    auto* lanes = const_cast<Lane*>(bad.get<Lane>("TLAN", n));
    auto* links = const_cast<uint16_t*>(bad.get<uint16_t>("TLNK", n));
    auto* ways = const_cast<Way*>(bad.get<Way>("WWAY", n));
    int refused = 0;
    Net other;
    const auto spoil = [&](auto& field, auto value) {
        const auto was = field;
        field = value;
        refused += !other.bind(bad, why);
        field = was;
    };
    spoil(lanes[5].first, 0xFFFFFFF0u);
    spoil(lanes[7].left, int16_t(31000));
    spoil(lanes[9].joint, int16_t(-1));
    spoil(links[3], uint16_t(60000));
    spoil(ways[2].b, uint16_t(65535));
    spoil(ways[4].count, uint16_t(1));
    must(refused == 6 && other.bind(bad, why), "damaged records are refused");
}

void lights() {
    // Ten minutes of a busy town: what the lamps show, and who had to wait for how long.
    Rig r(215, 262, 8.4f, 240, true, 1.4f);
    int clash = 0, wrong = 0, sets = 0, walks = 0, short_amber = 0;
    const uint32_t n = r.net.joints.n;
    std::vector<float> since(size_t(n) * 5, 0.f), amber(size_t(n) * 5, 0.f);
    std::vector<uint8_t> last(size_t(n) * 5, Red);
    float longest = 0;
    for (int k = 0; k < 10 * 1800; ++k) {
        r.one();
        for (uint32_t j = 0; j < n; ++j) {
            const Joint& q = r.net.joints[j];
            if (q.kind != Lights) continue;
            sets += k == 0;
            int open = 0;
            for (int g = 0; g < q.stages; ++g) {
                const size_t at = j * 5 + g;
                const Aspect a = r.net.aspect(int(j), g);
                open += a == Green || a == Amber;
                // red, red and amber, green, amber, and round again
                if (a != last[at]) {
                    wrong += last[at] == Red && a != RedAmber && k || last[at] == RedAmber && a != Green ||
                             last[at] == Green && a != Amber || last[at] == Amber && a != Red;
                    if (last[at] == Amber) short_amber += amber[at] < 2.9f;
                    amber[at] = 0;
                }
                if (a == Amber) amber[at] += kStep;
                last[at] = a;
                // Only those somebody waits for have to come round.
                since[at] = a == Green || !(r.net.lamps[j].calls >> g & 1) ? 0.f : since[at] + kStep;
                longest = (std::max)(longest, since[at]);
            }
            clash += open > 1;
            if (r.net.walkers_go(int(j), 0)) { ++walks; clash += open > 0; }
        }
    }
    char text[200];
    snprintf(text, sizeof text,
             "lights: %d sets, never two ways open at once nor with the walkers' green (%d), in the right order (%d)",
             sets, clash, wrong + short_amber);
    must(sets >= 6 && !clash && !wrong && !short_amber, text);
    snprintf(text, sizeof text, "lights: nobody waits for his stage for more than %.0f s, walkers get theirs (%d s)",
             longest, walks / 30);
    must(longest < 150 && walks > 600, text);
}

void on_foot_in_the_road() {
    // She steps into the way of a car on Victoria Bridge and stays there.
    Rig r(245, 236, 12, 120);
    r.go(40);
    int hit = 0, stopped = 0, horns = 0, tries = 0;
    float nearest = 1e9f;
    Obstacle me{};
    me.half = me.front = me.rear = .25f * M;
    me.person = 1;
    for (int trial = 0; trial < 6; ++trial) {
        int car = -1;
        for (int k = 0; k < 900 && car < 0; ++k) {
            r.w.count = 0;
            r.one();
            for (int i = 0; i < r.t.size(); ++i) {
                const Vehicle& c = r.t[i];
                if (c.doing == Driving && c.speed > 7 * M && r.net.lanes[c.lane].kind == Road &&
                    r.net.lanes[c.lane].length > 40 * M && hypotf(c.now.x - r.w.x, c.now.z - r.w.z) < 90 * kBlock) {
                    uint32_t h = 0;
                    float side = 0;
                    const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side) + 19 * M;
                    if (s > r.net.lanes[c.lane].length - 6 * M) continue;
                    const Spot q = r.net.at(c.lane, s, h);
                    bool free = true;                       // not on another one's bonnet
                    for (int j = 0; j < r.t.size(); ++j)
                        free &= j == i || r.t[j].doing == Nothing ||
                                hypotf(r.t[j].now.x - q.x, r.t[j].now.z - q.z) > 17 * M;
                    if (!free) continue;
                    me.x = q.x;
                    me.z = q.z;
                    car = i;
                    break;
                }
            }
        }
        if (car < 0) continue;
        ++tries;
        const uint32_t id = r.t[car].id;
        r.w.things = &me;
        r.w.count = 1;
        bool still = false;
        for (int k = 0; k < 8 * 30; ++k) {
            r.one();
            for (const Event& e : r.t.events()) {
                hit += e.what == Struck;
                horns += e.what == Horn;
                if (getenv("LOUD") && e.what == Struck) {
                    char line[600];
                    r.t.explain(e.slot, line, sizeof line);
                    printf("  trial %d step %d at %.1f %.1f, she at %.1f %.1f, %.1f m/s, car %d: %s\n", trial, k,
                           e.x / kBlock, e.z / kBlock, me.x / kBlock, me.z / kBlock, e.much / M, car, line);
                }
            }
            if (r.t[car].id == id && r.t[car].doing == Driving) {
                const Shape& b = shape(r.t[car].kind);
                const Vehicle& c = r.t[car];
                const float dx = me.x - c.now.x, dz = me.z - c.now.z, on = dx * sinf(c.now.yaw) + dz * cosf(c.now.yaw),
                            off = fabsf(dx * cosf(c.now.yaw) - dz * sinf(c.now.yaw));
                if (on > 0 && off < b.half) nearest = (std::min)(nearest, on - b.base * .5f - b.front);
                still |= c.speed < .3f * M;
            }
        }
        stopped += still;
        r.w.count = 0;
        r.go(6);
    }
    char text[200];
    snprintf(text, sizeof text,
             "somebody in the road: %d of %d cars stopped, none hit her (%d), the nearest %.1f m away, %d horns",
             stopped, tries, hit, nearest / M, horns);
    must(tries >= 4 && !hit && stopped >= tries - 1 && nearest > .3f * M && horns, text);
}

void beside_a_van() {
    // She appears beside a van or a step in front of it and stays: within half a minute it has gone round her, or it
    // sounds the horn.
    const Shape small = shape(Van);
    Shape big = small;                                      // as the game's model is
    big.half = 1.02f * M;
    set_shape(Van, big);
    int tries = 0, gone = 0, horned = 0, hit = 0;
    float slowest = 0;
    for (int trial = 0; trial < 14; ++trial) {
        Rig r(207, 100, 11, 90);
        const float ahead_ = (trial / 7 ? 1.6f : -1.2f) * M, side_ = (trial % 7 - 3) * .5f * M;
        int car = -1;
        for (int k = 0; k < 6000 && car < 0; ++k) {
            r.one();
            if (k < 600 + trial * 230) continue;
            for (int i = 0; i < r.t.size(); ++i) {
                const Vehicle& c = r.t[i];
                if (c.doing != Driving || c.kind == BusK || r.net.lanes[c.lane].flags & Country || c.kind != Van && k < 4500 ||
                    r.net.lanes[c.lane].kind != Road)
                    continue;
                float side = 0;
                const Lane& l = r.net.lanes[c.lane];
                const float s = r.net.nearest(c.lane, c.now.x, c.now.z, side);
                if (l.length < 60 * M || s < 12 * M || s > l.length - 30 * M || c.speed > 7 * M) continue;
                car = i;
                break;
            }
        }
        if (car < 0) continue;
        ++tries;
        const Vehicle v = r.t[car];
        const Shape& b = shape(v.kind);
        const float hx = sinf(v.now.yaw), hz = cosf(v.now.yaw), on = b.base * .5f + b.front + ahead_;
        const float off = ahead_ < 0 ? (side_ < 0 ? -1 : 1) * (b.half + .3f * M) + side_ * .3f : side_;
        Obstacle me{};
        me.x = v.now.x + hx * on - hz * off;
        me.z = v.now.z + hz * on + hx * off;
        me.half = me.front = me.rear = .25f * M;
        me.person = 1;
        r.w.things = &me;
        r.w.count = 1;
        float took = 0;
        int horns = 0;
        for (int k = 0; k < 40 * 30 && !took; ++k) {
            r.one();
            for (const Event& e : r.t.events()) {
                horns += e.what == Horn && e.slot == car;
                // she comes out of thin air: the first is not his fault
                hit += e.what == Struck && k > 60;
            }
            const Vehicle& c = r.t[car];
            if (c.id != v.id) { took = k * kStep; break; }
            const float lon = (me.x - c.now.x) * sinf(c.now.yaw) + (me.z - c.now.z) * cosf(c.now.yaw);
            if (lon < -b.base * .5f - b.rear - .3f * M) took = (k + 1) * kStep;
            if (getenv("LOUD") && k % 60 == 0) {
                char line[600];
                r.t.explain(car, line, sizeof line);
                printf("  trial %d (%.1f ahead, %.1f left) %.0f s: she is %.1f on, %s\n", trial, ahead_ / M, off / M,
                       k * kStep, lon / M, line);
            }
        }
        gone += took > 0;
        horned += !took && horns;
        if (getenv("LOUD")) printf("  trial %d: kind %d, %.1f s, %d horns\n", trial, v.kind, took, horns);
        slowest = (std::max)(slowest, took);
    }
    set_shape(Van, small);
    char text[200];
    snprintf(text, sizeof text,
             "beside a van: %d of %d went on, the slowest after %.0f s, %d more sounded the horn, %d ran into her",
             gone, tries, slowest, horned, hit);
    must(tries >= 10 && gone + horned == tries && gone >= tries * 7 / 10 && !hit, text);
}
void round_a_wreck() {
    // A car left across a lane: the others find their way past.
    Rig r(245, 236, 12, 160);
    r.go(20);
    int lane = -1;
    for (uint32_t i = 0; i < r.net.lanes.n; ++i) {
        const Lane& l = r.net.lanes[i];
        if (l.kind == Road && l.facing >= 0 && l.left < 0 && l.right < 0 && l.rank == 3 && l.length > 60 * M &&
            l.over > 3.f * kBlock) {
            const Point& p = r.net.points[l.first];
            if (hypotf(p.x - r.w.x, p.z - r.w.z) < 100 * kBlock) { lane = int(i); break; }
        }
    }
    if (lane < 0) { must(false, "no lane to put a wreck on"); return; }
    uint32_t h = 0;
    const Spot q = r.net.at(uint32_t(lane), r.net.lanes[lane].length * .5f, h);
    for (int k = 0; k < 3000; ++k) {                        // not on top of somebody
        bool free = true;
        for (int i = 0; i < r.t.size(); ++i)
            free &= r.t[i].doing == Nothing || r.t[i].doing == Parked ||
                    hypotf(r.t[i].now.x - q.x, r.t[i].now.z - q.z) > 24 * M;
        if (free) break;
        r.one();
    }
    Obstacle wreck{q.x, q.z, q.yaw + .2f, 0, 0, .86f * M, 2.2f * M, 2.2f * M, 0, 99};
    Obstacle nobody{};
    nobody.x = nobody.z = -9e6f;
    const Obstacle things[2] = {nobody, wreck};
    r.w.things = things;
    r.w.count = 2;
    int past = 0, through = 0;
    std::vector<uint32_t> before;
    for (int k = 0; k < 240 * 30; ++k) {
        r.one();
        for (int i = 0; i < r.t.size(); ++i) {
            const Vehicle& c = r.t[i];
            if (c.doing != Driving || int(c.lane) != lane) continue;
            float side = 0;
            const float s = r.net.nearest(uint32_t(lane), c.now.x, c.now.z, side);
            const bool known = std::find(before.begin(), before.end(), c.id) != before.end();
            if (s < r.net.lanes[lane].length * .5f - 9 * M && !known) before.push_back(c.id);
            if (s > r.net.lanes[lane].length * .5f + 7 * M && known) {
                ++past;
                before.erase(std::find(before.begin(), before.end(), c.id));
            }
            const Box b{wreck.x, wreck.z, sinf(wreck.yaw), cosf(wreck.yaw), wreck.half, wreck.front, wreck.rear};
            through += overlap(box_of(c), b) > .1f * M;
            if (getenv("LOUD") && k % 90 == 0 && hypotf(c.now.x - wreck.x, c.now.z - wreck.z) < 14 * M) {
                char line[600];
                r.t.explain(i, line, sizeof line);
                printf("  %.0f %.0f from %.1f: %s\n", k * kStep, s / M, r.net.lanes[lane].length * .5f / M, line);
            }
        }
    }
    char text[200];
    snprintf(text, sizeof text, "a wreck in the road: %d drove round it, nobody through it (%d)", past, through);
    must(lane >= 0 && past >= 2 && !through, text);
}

void handed_over() {
    Rig r(245, 236, 12, 160);
    r.go(20);
    int car = -1;
    for (int i = 0; i < r.t.size(); ++i) if (r.t[i].doing == Driving && r.t[i].speed > 6 * M) car = i;
    const Vehicle c = r.t[car];
    Handover h{};
    const bool ok = r.t.take(car, h);
    must(ok && h.id == c.id && h.driver && fabsf(hypotf(h.vx, h.vz) - c.speed) < .6f * M && r.t[car].doing == Nothing &&
             !r.t.take(car, h),
         "a car is handed over once, with the way it went");
    r.go(5);
    bool gone = true;
    for (int i = 0; i < r.t.size(); ++i) gone &= r.t[i].doing == Nothing || r.t[i].id != c.id;
    must(gone, "and is forgotten");
    int other = -1;
    for (int i = 0; i < r.t.size(); ++i) if (r.t[i].doing == Driving) other = i;
    r.t.shot(other);
    bool startled = false;
    r.t.alarm(r.w.x, r.w.z, 40 * kBlock);
    for (const Event& e : r.t.events()) startled |= e.what == Startled;
    must(startled, "shots startle the drivers");
}

void ambulance() {
    Rig r(240, 250, 17.4f, 260, false, 1.5f);
    r.go(60);
    const float x = 208 * kBlock, z = 141 * kBlock;
    const int me = r.t.summon(Ambulance, x, z);
    must(me >= 0, "an ambulance is sent");
    if (me < 0) return;
    const uint32_t id = r.t[me].id;
    int aside = 0;
    float took = 0;
    float all = 0, n = 0;
    const float far_ = hypotf(r.t[me].now.x - x, r.t[me].now.z - z);
    for (int k = 0; k < 240 * 30 && !took; ++k) {
        r.one();
        for (int i = 0; i < r.t.size(); ++i) aside += r.t[i].doing == Driving && r.t[i].why == ForSirens;
        if (getenv("LOUD") && k % 150 == 0) {
            char line[600];
            r.t.explain(me, line, sizeof line);
            printf("  %.0f (%.1f %.1f) %s\n", k * kStep, r.t[me].now.x / kBlock, r.t[me].now.z / kBlock, line);
            int q = me;
            for (int d = 0; d < 6 && r.t[q].whom >= 0 && r.t[q].why != People && r.t[q].whom != me; ++d) {
                q = r.t[q].whom;
                r.t.explain(q, line, sizeof line);
                printf("        behind (%.1f %.1f) %s\n", r.t[q].now.x / kBlock, r.t[q].now.z / kBlock, line);
            }
        }
        if (r.t[me].id != id) break;
        all += r.t[me].speed;
        ++n;
        if (r.t[me].doing == Serving) took = k * kStep;
    }
    char text[200];
    snprintf(text, sizeof text,
             "it covers %.0f m as the crow flies in %.0f s (%.1f m/s on the way), %d steps of others making way",
             far_ / M, took, all / (std::max)(n, 1.f) / M, aside);
    must(took > 0 && took < 120, text);
}

// Six at once, all over the town: every one of them gets to where it was sent for.
// Whom he waits for, and whom that one waits for.
std::string queue_of(Rig& r, int slot) {
    std::string all;
    for (int k = 0; k < 7 && slot >= 0 && slot < r.t.size() && r.t[slot].doing != Nothing; ++k) {
        char s[600];
        r.t.explain(slot, s, sizeof s);
        if (k) all += "\n        for ";
        all += s;
        if (r.t[slot].why == People) break;
        slot = r.t[slot].whom;
    }
    return all;
}
void sirens() {
    static const char* const why_name[16] = {"nobody", "follows", "lights", "no room", "people", "junction", "no gap", "polite", "wrong lane", "in the way", "sirens", "?", "?", "?", "?", "?"};
    static const float at[][2] = {{208, 141}, {190, 172.7f}, {199, 297}, {245, 236}, {230, 330}, {150, 290}, {262, 300}, {205, 95}, {245, 200}, {210, 260}, {180, 230}, {250, 270},
                                {199, 297}, {203.5f, 306.5f}, {212, 331}, {194, 158.6f}, {335, 118}, {190, 172.7f}};       // the last six: where somebody has been run down (MINDS)
    const int places = int(std::size(at));
    std::vector<float> took;
    int lost = 0, tried = 0;
    float off = 0;
    const int rounds = getenv("LONG") ? 16 : 6;             // one call says little: the same place takes 14 s at one hour and a minute at another
    for (int round = 0; round < rounds; ++round) {
        Rig r(212, 230, 8.1f + round * (12.f / rounds), 260 + round, true);      // with people: they hold up a siren more than the cars do
        r.go(30);
        int slot[6];
        uint32_t id[6];
        bool there[6] = {};
        float why[6][16] = {}, halt[6] = {}, worst[6] = {}, way[6] = {};
        std::string said[6];
        for (int k = 0; k < 6; ++k) {
            const float* const p = at[(round * 5 + k * 3) % places];
            slot[k] = r.t.summon(k % 2 ? Ambulance : Police, p[0] * kBlock, p[1] * kBlock);
            id[k] = slot[k] >= 0 ? r.t[slot[k]].id : 0;
            tried += slot[k] >= 0;
            r.t.hold(slot[k], 400);
            r.go(2);
        }
        int at_round = -1, at_car = -1;                     // WATCH=ROUND,CAR: that one every three seconds
        if (const char* q = getenv("WATCH")) sscanf(q, "%d,%d", &at_round, &at_car);
        for (int i = 0; i < 200 * 30; ++i) {
            r.one();
            if (round == at_round && i % 90 == 0 && slot[at_car] >= 0 && !there[at_car]) printf("    %d s: %s\n", i / 30, queue_of(r, slot[at_car]).c_str());
            if (getenv("LOUD")) for (int k = 0; k < 6; ++k) {   // what has cost it its time
                if (slot[k] < 0 || there[k] || r.t[slot[k]].id != id[k]) continue;
                const auto& c = r.t[slot[k]];
                way[k] += fabsf(c.speed) * kStep;
                if (fabsf(c.speed) > 1 * M) { halt[k] = 0; continue; }
                why[k][c.why & 15] += kStep;
                if ((halt[k] += kStep) > worst[k]) {
                    if (worst[k] < 6 && halt[k] >= 6) said[k] = queue_of(r, slot[k]);
                    worst[k] = halt[k];
                }
            }
            for (int k = 0; k < 6; ++k) {
                if (slot[k] < 0 || there[k] || !r.t.there(slot[k], id[k])) continue;
                there[k] = true;
                const float* const p = at[(round * 5 + k * 3) % places];
                const float d = hypotf(r.t[slot[k]].now.x - p[0] * kBlock, r.t[slot[k]].now.z - p[1] * kBlock);
                off = (std::max)(off, d);
                took.push_back(i * kStep + 2 * (6 - k));
                if (getenv("LOUD")) {
                    printf("  round %d car %d there after %.0f s and %.0f m, %.0f m off; stood", round, k, took.back(), way[k] / M, d / M);
                    for (int y = 0; y < 16; ++y) if (why[k][y] > .5f) printf(" %s %.0f", why_name[y], why[k][y]);
                    printf("\n%s%s%s", said[k].empty() ? "" : "      ", said[k].c_str(), said[k].empty() ? "" : "\n");
                }
            }
        }
        for (int k = 0; k < 6; ++k) {
            if (slot[k] < 0 || there[k]) continue;
            ++lost;
            printf("  round %d car %d (#%u) never came: %s\n%s\n", round, k, id[k], queue_of(r, slot[k]).c_str(), said[k].c_str());
        }
    }
    std::sort(took.begin(), took.end());
    char text[240];
    snprintf(text, sizeof text, "sirens: %d sent for, %d never came; half of them there in %.0f s, nine of ten in %.0f; the furthest stopped %.0f m off", tried, lost, took.empty() ? 0.f : took[took.size() / 2],
             took.empty() ? 0.f : took[took.size() * 9 / 10], off / M);
    must(tried >= 20 && !lost && took[took.size() / 2] < 45 && took[took.size() * 9 / 10] < 90 && off < 90 * M, text);
}

void bus_day() {
    Rig r(235, 270, 17.2f, 200, true);
    int open = 0, shut = 0;
    float seats = 0;
    std::vector<uint16_t> numbers;
    int queue = 0;
    for (int k = 0; k < 12 * 60 * 30; ++k) {
        r.v.hour = 17.2f + k * kStep * 20 / 3600;
        r.one();
        for (const Event& e : r.t.events()) {
            if (e.what == DoorsOpen) { ++open; numbers.push_back(r.t[e.slot].route); }
            if (e.what == DoorsShut) ++shut;
        }
        for (const StopBoard& h : r.net.halt) if (h.bus >= 0) seats = (std::max)(seats, 30 - h.seats);
        queue = (std::max)(queue, r.p.stats().queueing);
    }
    std::sort(numbers.begin(), numbers.end());
    const int routes = int(std::unique(numbers.begin(), numbers.end()) - numbers.begin());
    char text[200];
    snprintf(text, sizeof text,
             "buses: %d stops made on %d routes in twelve minutes, up to %d people in the queues, %.0f boarded one bus",
             open, routes, queue, seats);
    must(open >= 10 && routes >= 3 && shut >= open - 12 && queue > 0 && seats > 0, text);
}

void smooth() {
    // What is drawn must not jump, and nothing may come or go in sight.
    Rig r(215, 262, 8.4f, 300, true, 1.5f);
    r.v.hour = 8.4f;
    r.w.watched = r.v.watched = true;
    r.w.ex = r.v.ex = 201 * kBlock;
    r.w.ez = r.v.ez = 236 * kBlock;
    r.w.lx = r.v.lx = 0;
    r.w.lz = r.v.lz = 1;
    r.go(2);
    float leap = 0, turn = 0, stride = 0;
    int popped = 0, vanished = 0, popped_people = 0, born = 0;
    std::vector<uint32_t> cars(size_t(r.t.size()), 0), men(size_t(r.p.size()), 0xFFFFFFFF);
    std::vector<char> was_out(size_t(r.p.size()), 0);
    const auto sight = [&](float x, float z) {
        const float dx = x - r.w.ex, dz = z - r.w.ez, d = hypotf(dx, dz);
        return d < r.v.far_ && dz > .5f * d && r.net.sees(r.w.ex, r.w.ez, x, z);
    };
    for (int k = 0; k < 90 * 30; ++k) {
        r.one();
        for (int i = 0; i < r.t.size(); ++i) {
            const Vehicle& c = r.t[i];
            if (c.doing == Nothing) { cars[i] = 0; continue; }
            if (c.id != cars[i]) {
                if (k && sight(c.now.x, c.now.z) && r.net.lanes[c.lane].kind == Road) {
                    ++popped;
                    if (getenv("LOUD")) printf("  %.1f s: %u kind %d route %d came in sight at %.1f %.1f, %.0f m off\n", k * kStep, c.id, c.kind, c.route, c.now.x / kBlock, c.now.z / kBlock, hypotf(c.now.x - r.w.ex, c.now.z - r.w.ez) / M), [&] { char line[600]; r.t.explain(i, line, sizeof line); printf("      %s\n", line); }();
                }
                born += k > 0;
                cars[i] = c.id;
                continue;
            }
            leap = (std::max)(leap, hypotf(c.now.x - c.was.x, c.now.z - c.was.z) - fabsf(c.speed) * kStep * 1.35f);
            turn = (std::max)(turn, fabsf(turn_to(c.was.yaw, c.now.yaw)));
            if (getenv("LOUD") &&
                (fabsf(turn_to(c.was.yaw, c.now.yaw)) > .15f ||
                 hypotf(c.now.x - c.was.x, c.now.z - c.was.z) - fabsf(c.speed) * kStep * 1.35f > .1f * M)) {
                char line[600];
                r.t.explain(i, line, sizeof line);
                printf("  %.2f turn %.1f leap %.2f: %s\n", k * kStep, turn_to(c.was.yaw, c.now.yaw) * 57.3f,
                       hypotf(c.now.x - c.was.x, c.now.z - c.was.z) / M, line);
            }
        }
        for (int i = 0; i < r.p.size(); ++i) {
            const walkers::Walker& c = r.p[i];
            if (c.doing == walkers::Away) {
                if (was_out[i]) {
                    const Place* at = c.place >= 0 ? &r.net.places[c.place] : nullptr;
                    if (sight(c.now.x, c.now.z) && !(at && hypotf(at->x - c.now.x, at->z - c.now.z) < 1.3f * kBlock))
                        ++vanished;
                }
                was_out[i] = 0;
                men[i] = 0xFFFFFFFF;
                continue;
            }
            if (c.id != men[i]) {
                men[i] = c.id;
                if (k && sight(c.now.x, c.now.z)) {
                    bool door = false;               // out of a door, or off a bus
                    for (const Place& q : r.net.places)
                        door |= (q.kind <= Hall || q.kind == BusStop || q.kind == Brink) &&
                                hypotf(q.x - c.now.x, q.z - c.now.z) < 1.2f * kBlock;
                    popped_people += !door;
                }
            } else stride = (std::max)(stride, apart(c.was, c.now));
            was_out[i] = 1;
        }
    }
    char text[240];
    snprintf(text, sizeof text,
             "nothing jumps: a car at most %.2f m beyond its speed and %.1f degrees a step, a walker %.2f m", leap / M,
             turn * 57.3f, stride / M);
    must(leap < .10f * M && turn < .2f && stride < .30f * M, text);
    snprintf(text, sizeof text, "nothing comes or goes in sight: %d cars, %d and %d people (%d cars came elsewhere)",
             popped, popped_people, vanished, born);
    must(!popped && !popped_people && !vanished && born > 5, text);
}

void same_again() {
    uint32_t sum[2];
    for (int k = 0; k < 2; ++k) {
        Rig r(215, 270, 12.5f, 150, true);
        r.go(30);
        sum[k] = 17;
        for (int i = 0; i < r.t.size(); ++i)
            sum[k] = mix(sum[k] ^ uint32_t(r.t[i].now.x) * 31u ^ uint32_t(r.t[i].now.z) ^ r.t[i].id);
        for (int i = 0; i < r.p.size(); ++i)
            sum[k] = mix(sum[k] ^ uint32_t(r.p[i].now.x) * 31u ^ uint32_t(r.p[i].now.z) ^ r.p[i].id);
    }
    must(sum[0] == sum[1], "the same seed gives the same town");
}

void diaries() {
    Rig r(215, 270, 12, 8, true);
    r.go(.1f);
    walkers::Entry a[20], b[20];
    int broken = 0, differ = 0, lines = 0, out_kinds[walkers::Purposes]{};
    for (uint32_t c = 0; c < uint32_t(r.p.citizens()); ++c) {
        const int n = r.p.diary(c, 3, a, 20), m = r.p.diary(c, 3, b, 20);
        differ += n != m || memcmp(a, b, size_t(n) * sizeof(walkers::Entry));
        lines += n;
        for (int i = 0; i < n; ++i) {
            const bool bad =
                a[i].until < a[i].from || i && a[i].from < a[i - 1].from || a[i].from < 4 || a[i].from > 31;
            broken += bad;
            if (bad && getenv("LOUD"))
                printf("  citizen %u line %d of %d: %.2f to %.2f for %d after %.2f\n", c, i, n, a[i].from, a[i].until,
                       a[i].purpose, i ? a[i - 1].from : 0);
            ++out_kinds[a[i].purpose];
        }
        broken += n && a[0].place != a[n - 1].place && a[n - 1].purpose != walkers::ToHome;
    }
    char text[200];
    snprintf(
        text, sizeof text,
        "diaries: %d citizens, %.1f lines each, in order (%d not) and the same whenever asked (%d not); work %d "
        "school %d pub %d sights %d",
        r.p.citizens(), float(lines) / r.p.citizens(), broken, differ, out_kinds[walkers::ToWork],
        out_kinds[walkers::ToSchool], out_kinds[walkers::ToPub], out_kinds[walkers::ToSee]);
    must(!broken && !differ && out_kinds[walkers::ToWork] > 3000 && out_kinds[walkers::ToSchool] > 400 &&
             out_kinds[walkers::ToPub] > 300 && out_kinds[walkers::ToSee] > 1000,
         text);
    const float hours[] = {3, 5.5f, 8.2f, 10.5f, 12.8f, 15, 17.5f, 20, 22.5f};
    int out[9];
    for (int i = 0; i < 9; ++i) {
        Rig q(215, 270, hours[i], 8, true);
        q.go(.1f);
        q.go(4.2f);
        out[i] = q.p.stats().abroad_all;
    }
    snprintf(text, sizeof text,
             "out of doors at 3, 5:30, 8:12, 10:30, 12:48, 15, 17:30, 20 and 22:30: %d %d %d %d %d %d %d %d %d", out[0],
             out[1], out[2], out[3], out[4], out[5], out[6], out[7], out[8]);
    must(out[0] < out[3] / 4 && out[2] > out[1] && out[4] > 1500 && out[6] > out[7] && out[7] > out[8] &&
             out[8] > out[0],
         text);
}

void one_life() {
    // Stay with one citizen from morning to night, the clock twice as fast as the game's.
    Rig r(215, 270, 5, 8, true);
    r.v.rate = 40;
    r.go(.1f);
    walkers::Entry e[20];
    uint32_t who = 0;
    int n = 0;
    for (uint32_t c = 40; c < 9000; c += 4) {
        n = r.p.diary(c, r.v.day, e, 20);
        int outside = 0;
        for (int i = 0; i < n; ++i) outside += e[i].doing != walkers::Away;
        if (n >= 7 && outside >= 2 && e[0].place != e[1].place) { who = c; break; }
    }
    r.p.follow(int64_t(who));
    std::vector<uint16_t> visited;
    float hour = 5, jump = 0;
    walkers::Pose last{};
    bool out = false;
    int seen = 0, trips = 0;
    while (hour < 27.8f) {
        const int slot = r.p.slot_of(who);
        if (slot >= 0) { r.v.x = r.w.x = r.p[slot].now.x; r.v.z = r.w.z = r.p[slot].now.z; }
        r.v.hour = std::fmod(hour, 24.f);
        r.one();
        hour += kStep * 40 / 3600;
        const int now = r.p.slot_of(who);
        if (getenv("LOUD") && now >= 0 && int(hour * 60) % 20 == 0 &&
            int(hour * 60) != int((hour - kStep * 40 / 3600) * 60)) {
            char line[600];
            r.p.explain(now, line, sizeof line);
            int close = 0;
            for (int i = 0; i < r.p.size(); ++i)
                close += r.p[i].doing != walkers::Away && apart(r.p[i].now, r.p[now].now) < 5 * M;
            printf("  %.2f (%d near) %s\n", hour, close, line);
        }
        if (now < 0) { out = false; continue; }
        const walkers::Walker& q = r.p[now];
        ++seen;
        if (!out) ++trips;
        else jump = (std::max)(jump, apart(last, q.now));
        out = true;
        last = q.now;
        if (visited.empty() || visited.back() != uint16_t(q.place)) visited.push_back(uint16_t(q.place));
    }
    // Everything in the diary, in the diary's order; somewhere to sit may have been another bench.
    int at = 0, missing = 0;
    for (int i = 1; i < n && e[i].from < 24; ++i) {
        int k = at;
        while (k < int(visited.size()) && visited[k] != e[i].place) ++k;
        if (k < int(visited.size())) at = k; else ++missing;
    }
    if (getenv("LOUD")) {
        printf("  ends at slot %d hour %.1f\n", r.p.slot_of(who), hour);
        for (int i = 0; i < n; ++i)
            printf("  %5.2f %5.2f place %d kind %d why %d does %d\n", e[i].from, e[i].until, e[i].place,
                   r.net.places[e[i].place].kind, e[i].purpose, e[i].doing);
        for (uint16_t q : visited) printf("  was at %d", q);
        printf("\n");
    }
    char text[240];
    snprintf(
        text, sizeof text,
        "a day with citizen %u: %d lines, %d walks, %d minutes on foot or on a bench, %d places missed, never "
        "more than %.2f m a step",
        who, n, trips, seen / 1800, missing, jump / M);
    must(who && !missing && trips >= 3 && jump < .35f * M, text);
}

void danger() {
    Rig r(200, 292, 12.7f, 8, true);
    r.go(20);
    const float x = r.v.x, z = r.v.z;
    std::vector<std::pair<uint32_t, float>> near_;
    for (int i = 0; i < r.p.size(); ++i) {
        const walkers::Walker& c = r.p[i];
        const float d = hypotf(c.now.x - x, c.now.z - z);
        if (c.doing != walkers::Away && d < 16 * kBlock) near_.push_back({c.id, d});
    }
    r.p.alarm(x, z, 26 * kBlock);
    int running = 0;
    r.go(1);
    for (int i = 0; i < r.p.size(); ++i) running += r.p[i].doing == walkers::Run;
    r.go(7);
    int fled = 0, scared = 0, down = 0;
    for (const auto& q : near_) {
        const int s = r.p.slot_of(q.first);
        if (s < 0) { ++fled; continue; }
        const float d = hypotf(r.p[s].now.x - x, r.p[s].now.z - z);
        const bool away = d > q.second + 4 * kBlock || d > 20 * kBlock;
        fled += away;
        down += !away && (r.p[s].doing == walkers::Cower || r.p[s].doing == walkers::Run);
        if (!away && getenv("LOUD")) {
            char line[600];
            r.p.explain(s, line, sizeof line);
            printf("  from %.1f to %.1f: %s\n", q.second / kBlock, d / kBlock, line);
        }
        scared += r.p[s].mood == walkers::Scared;
    }
    char text[240];
    snprintf(
        text, sizeof text,
        "shots in the market: %d run, after eight seconds %d of %d within forty metres are well away, %d more "
        "cower or push through the crowd",
        running, fled, int(near_.size()), down);
    must(near_.size() > 20 && running > int(near_.size()) / 2 && fled > int(near_.size()) * 6 / 10 &&
             fled + down > int(near_.size()) * 97 / 100,
         text);
    r.go(40);
    int calm = 0, all = 0;
    for (int i = 0; i < r.p.size(); ++i)
        if (r.p[i].doing != walkers::Away) {
            ++all;
            calm += r.p[i].doing != walkers::Run;
        }
    must(calm == all, "and life goes on");
    // An accident draws a crowd.
    r.p.spectacle(x + 6 * kBlock, z, 40);
    int gaping = 0;
    for (int k = 0; k < 15 * 30; ++k) {
        r.one();
        int g = 0;
        for (int i = 0; i < r.p.size(); ++i) g += r.p[i].doing == walkers::Gape;
        gaping = (std::max)(gaping, g);
    }
    snprintf(text, sizeof text, "an accident: up to %d stand and look", gaping);
    must(gaping >= 8, text);
}

void market() {
    // Saturday is market day. She stands in the middle of it: the place has to be the fullest in town.
    const struct {
        int day;
        float hour;
        int least;
    } when[] = {{6, 8.3f, 12}, {6, 9.5f, 45}, {6, 11, 60}, {6, 14, 45}, {3, 12.8f, 30}, {0, 11, 10}};
    char text[300];
    double jump = 0;
    for (const auto& q : when) {
        // Yesterday she was somewhere else; now she is here.
        Rig r(80, 120, q.hour, 60, true);
        r.v.day = q.day;
        r.go(10);
        r.w.x = 198620;
        r.w.z = 295936;
        r.v.person = r.v.watched = true;
        r.v.px = r.v.x = r.v.ex = 198620;
        r.v.pz = r.v.z = r.v.ez = 295936;
        r.v.phalf = r.v.plen = .25f * M;
        int near_ = 0, at_stalls = 0, walking = 0, seen = 0, first = 0;
        for (int k = 0; k < 90 * 30; ++k) {
            r.v.hour = q.hour + k * kStep * 20 / 3600;
            const double t0 = now_ms();
            r.one();
            if (!k) jump = (std::max)(jump, now_ms() - t0);
            if (k != 30 && (k < 30 * 30 || k % 90)) continue;
            int n = 0;
            for (int i = 0; i < r.p.size(); ++i) {
                const walkers::Walker& c = r.p[i];
                if (c.doing == walkers::Away || hypotf(c.now.x - r.v.x, c.now.z - r.v.z) > 30 * M) continue;
                ++n;
                if (k == 30) continue;
                at_stalls += c.doing == walkers::Browse;
                walking += c.doing == walkers::Walk || c.doing == walkers::Hurry;
            }
            if (k == 30) { first = n; continue; }
            near_ += n;
            ++seen;
        }
        snprintf(
            text, sizeof text,
            "market on day %d at %.1f: %d within thirty metres after a second, then %d on average (%d at the "
            "stalls, %d walking), %d out in all",
            q.day, q.hour, first, near_ / seen, at_stalls / seen, walking / seen, r.p.stats().out);
        must(near_ / seen >= q.least && near_ / seen < 420 && first >= q.least / 2, text);
    }
    snprintf(text, sizeof text, "to fill the streets after a jump takes %.0f ms, once", jump);
    must(jump < 120, text);
}
void rain() {
    Rig r(215, 270, 12.7f, 8, true);
    r.v.rain = 1;
    r.go(40);
    int umbrellas = 0, hurry = 0, sitting = 0, all = 0;
    for (int i = 0; i < r.p.size(); ++i) {
        const walkers::Walker& c = r.p[i];
        if (c.doing == walkers::Away) continue;
        ++all;
        umbrellas += (c.extra & walkers::Umbrella) != 0;
        hurry += c.doing == walkers::Hurry;
        sitting += c.doing == walkers::Sit || c.doing == walkers::Lie;
    }
    char text[200];
    snprintf(text, sizeof text, "rain: of %d people %d under umbrellas, %d hurry, %d still sit", all, umbrellas, hurry,
             sitting);
    must(umbrellas > all / 3 && hurry > all / 8 && sitting < all / 12, text);
}

void she_among_them() {
    // Walking straight through the market, nobody walks into her; then the same way in a car.
    Rig r(200, 292, 12.7f, 8, true);
    r.go(20);
    r.v.person = true;
    r.v.phalf = r.v.plen = .25f * M;
    float closest = 1e9f;
    for (int k = 0; k < 24 * 30; ++k) {
        r.v.px = (186 + k * .00f) * kBlock + k * 1.6f * M * kStep;
        r.v.pz = 291 * kBlock;
        r.v.pvx = 1.6f * M;
        r.one();
        if (k < 60) continue;
        for (int i = 0; i < r.p.size(); ++i) {
            const walkers::Walker& c = r.p[i];
            const float d = hypotf(c.now.x - r.v.px, c.now.z - r.v.pz);
            if (getenv("LOUD") && c.doing != walkers::Away && d < .45f * M) {
                char line[600];
                r.p.explain(i, line, sizeof line);
                printf("  %d she at %.2f %.2f, %.2f m: %s\n", k, r.v.px / kBlock, r.v.pz / kBlock, d / M, line);
            }
            if (c.doing != walkers::Away) closest = (std::min)(closest, d);
        }
    }
    char text[200];
    snprintf(text, sizeof text, "she walks through the market: no walker's middle comes nearer than %.2f m",
             closest / M);
    must(closest > .22f * M, text);
    r.v.phalf = .9f * M;
    r.v.plen = 2.2f * M;
    const int before = r.p.stats().hit;
    int leaping = 0;
    for (int k = 0; k < 8 * 30; ++k) {
        r.v.px = 186 * kBlock + k * 6 * M * kStep;
        r.v.pvx = 6 * M;
        r.one();
        for (int i = 0; i < r.p.size(); ++i) leaping += r.p[i].doing == walkers::Run;
    }
    snprintf(text, sizeof text, "and drives through it: people leap aside (%d steps), %d too late", leaping,
             r.p.stats().hit - before);
    must(leaping > 0, text);
}

void feet_on_the_ground(float minutes) {
    // Nobody in a wall or in the river, wherever the day takes them; heights are the ground's.
    Rig r(215, 270, 7.5f, 8, true);
    int wall = 0, wet = 0, air = 0;
    std::vector<std::pair<int, int>> spots;
    long long all = 0;
    for (int k = 0; k < int(minutes * 1800); ++k) {
        r.v.hour = 7.5f + k * kStep * 60 / 3600;
        r.v.rate = 60;
        r.one();
        if (getenv("TRACEW")) {
            const int j = r.p.slot_of(uint32_t(atoi(getenv("TRACEW"))));
            if (j >= 0 && k % 15 == 0) {
                char line[600];
                r.p.explain(j, line, sizeof line);
                printf("  %.1f %s\n", k * kStep, line);
            }
        }
        static int lost = 0;
        if (getenv("LOUD") && r.p.stats().lost != lost) {
            lost = r.p.stats().lost;
            char line[600];
            const int j = r.p.slot_of(uint32_t(r.p.last_lost()));
            if (j >= 0) { r.p.explain(j, line, sizeof line); printf("  lost %d at %.1f: %s\n", lost, k * kStep, line); }
        }
        if (k % 5) continue;
        for (int i = 0; i < r.p.size(); ++i) {
            const walkers::Walker& c = r.p[i];
            if (c.doing == walkers::Away) continue;
            ++all;
            // The raster's cells are half a metre: deep in means in on every side.
            int in = 0, water = 0;
            for (int e = 0; e < 4; ++e) {
                const int s = r.net.lies(c.now.x + (e & 1 ? 230.f : -230.f), c.now.z + (e & 2 ? 230.f : -230.f));
                in += s >= 0 && s & 16;
                water += s >= 0 && (s & 7) == 6;
            }
            wall += in == 4;
            if (getenv("LOUD") && in == 4) {
                const int at = int(c.now.x / 2048) * 512 + int(c.now.z / 2048);
                auto it = std::find_if(spots.begin(), spots.end(), [&](const auto& q) { return q.first == at; });
                if (it == spots.end()) {
                    spots.push_back({at, 1});
                    char line[600];
                    r.p.explain(i, line, sizeof line);
                    if (spots.size() < 24) printf("  %s\n", line);
                } else ++it->second;
            }
            if (getenv("LOUD") && water == 4) {
                char line[600];
                r.p.explain(i, line, sizeof line);
                printf("  wet at %.1f: %s\n", k * kStep, line);
            }
            wet += water == 4;
            air += fabsf(c.now.y - r.net.height(c.now.x, c.now.z)) > 60;
        }
    }
    char text[200];
    snprintf(text, sizeof text, "%lld looks at people: %d in a wall, %d in the river, %d off the ground", all, wall,
             wet, air);
    must(all > 100000 && wall < all / 20000 && !wet && !air, text);
}

void rush(float minutes) {
    // Two hours in the thick of it, both together. The drivers' hour stands still at half past eight.
    Rig r(215, 270, 8.4f, 300, true);
    Watch k;
    float worst = 0;
    std::vector<float> still(size_t(r.t.size()), 0.f);
    double slowest = 1e9, moved = 0;
    float last = 0;
    int minutes_slow = 0;
    for (int i = 0; i < int(minutes * 1800); ++i) {
        r.v.hour = float(std::fmod(8.4 + i * kStep * 20 / 3600., 24.));
        r.one();
        k.cars(r.net, r.t, false);
        k.sum_cars += r.t.stats().driving;
        ++k.steps;
        if (getenv("TRACE") && i % 6 == 0) {
            int a = 0, b = 0;
            float t0 = 0, t1 = 0;
            sscanf(getenv("TRACE"), "%d,%d,%f,%f", &a, &b, &t0, &t1);
            for (int j = 0; j < r.t.size(); ++j)
                if (i * kStep >= t0 && i * kStep < t1 && r.t[j].doing != Nothing &&
                    (int(r.t[j].id) == a || int(r.t[j].id) == b)) {
                    char line[600];
                    r.t.explain(j, line, sizeof line);
                    printf("  %.1f (%.1f %.1f) %s\n", i * kStep, r.t[j].now.x / kBlock, r.t[j].now.z / kBlock, line);
                }
        }
        if (getenv("KNOT")) {                               // who holds whom, when somebody in a junction gives up
            for (int j = 0; j < r.t.size(); ++j)
                if (still[j] >= float(atof(getenv("KNOT"))) && still[j] < float(atof(getenv("KNOT"))) + kStep * .9f &&
                    r.t[j].why == InJunction) {
                    printf("  knot at %.1f\n", i * kStep);
                    for (int q = j, d = 0; d < 9 && q >= 0; ++d) {
                        char line[600];
                        r.t.explain(q, line, sizeof line);
                        printf("      (%.1f %.1f) %s\n", r.t[q].now.x / kBlock, r.t[q].now.z / kBlock, line);
                        q = r.t[q].why == People ? -1 : r.t[q].whom;
                    }
                }
        }
        if (getenv("LOUD") && i % 30 == 0) {
            stood.assign(still.begin(), still.end());
            lose(r.t);
        }
        for (int j = 0; j < r.t.size(); ++j) {
            still[j] = r.t[j].doing == Driving && r.t[j].speed < .3f * M ? still[j] + kStep : 0.f;
            worst = (std::max)(worst, still[j]);
        }
        if (i % 9000 == 8999) {
            const float now = r.t.stats().travelled,
                        speed = (now - last) / M / 300 / (std::max)(r.t.stats().driving, 1);
            slowest = (std::min)(slowest, double(speed));
            minutes_slow += speed < 1.2f;
            if (getenv("LOUD")) {
                printf("  %3d min: %.1f m/s, %d driving, %d dissolved\n", (i + 1) / 1800, speed, r.t.stats().driving,
                       r.t.stats().dissolved);
                if (speed < 2) lost(r.net);
                losses.clear();
            }
            moved += now - last;
            last = now;
        }
    }
    const Stats s = r.t.stats();
    if (getenv("LOUD"))
        for (const Watch::Touch& q : k.seen)
            printf("  %u and %u, %.2f m, from %.1f s at %.1f %.1f, lanes %d %d\n", uint32_t(q.key >> 32),
                   uint32_t(q.key), q.deep / M, q.when, q.x / kBlock, q.z / kBlock, q.la, q.lb);
    char text[300];
    snprintf(
        text, sizeof text,
        "%.0f minutes at rush hour, %.0f vehicles on the move: %.1f m/s on average, %.1f in the slowest five "
        "minutes, %d came and %d left, %d had to be taken away, longest halt %.0f s",
        minutes, k.sum_cars / k.steps, moved / M / (minutes * 60) / (k.sum_cars / k.steps), slowest, s.born, s.left,
        s.dissolved, worst);
    must(!minutes_slow && s.dissolved < s.left / 25, text);
    snprintf(text, sizeof text,
             "no car through another: %d pairs touched, %.2f m at the deepest; wheels off the road %d of %.0f", k.pairs,
             k.deepest / M, k.off_road, k.sum_cars * 4);
    must(k.deepest < .7f * M && k.pairs < minutes / 4 + 2, text);
    snprintf(text, sizeof text,
             "nobody stuck: %d arrived, at most %d stood still for more than six seconds against their will",
             r.p.stats().arrived, r.p.stats().most_stuck);
    must(r.p.stats().most_stuck < 40, text);
}

void speed_test() {
    Rig r(215, 270, 12.8f, 300, true, 3);
    r.go(20);
    double cars = 0, men = 0, worst = 0;
    int n = 0, out = 0, there = 0;
    for (int k = 0; k < 40 * 30; ++k) {
        const double a = now_ms();
        r.t.step(r.w);
        const double b = now_ms();
        r.p.step(r.v, r.t);
        const double c = now_ms();
        cars += b - a;
        men += c - b;
        worst = (std::max)(worst, c - b);
        ++n;
        out = (std::max)(out, r.p.stats().out);
        there = (std::max)(there, r.t.stats().driving + r.t.stats().parked);
    }
    char text[200];
    snprintf(text, sizeof text, "a step with %d walkers takes %.2f ms (worst %.2f), with %d vehicles %.2f ms", out,
             men / n, worst, there, cars / n);
    must(men / n < 1.5 && cars / n < 1., text);
}

#include "city_traffic_out_cases.inl"

void cases() {
    const bool quick = getenv("QUICK") != nullptr;
    if (const char* one = getenv("ONE")) {
        if (out_case(one)) return;
        if (!strcmp(one, "lights")) lights();
        if (!strcmp(one, "diaries")) diaries();
        if (!strcmp(one, "road")) on_foot_in_the_road();
        if (!strcmp(one, "danger")) danger();
        if (!strcmp(one, "she")) she_among_them();
        if (!strcmp(one, "van")) beside_a_van();
        if (!strcmp(one, "market")) market();
        if (!strcmp(one, "buses")) bus_day();
        if (!strcmp(one, "wreck")) round_a_wreck();
        if (!strcmp(one, "ambulance")) ambulance();
        if (!strcmp(one, "sirens")) sirens();
        if (!strcmp(one, "smooth")) smooth();
        if (!strcmp(one, "life")) one_life();
        if (!strcmp(one, "feet")) feet_on_the_ground(getenv("LONG") ? 16.f : 4.f);
        if (!strcmp(one, "speed")) speed_test();
        if (!strcmp(one, "rush")) rush(getenv("MIN") ? float(atof(getenv("MIN"))) : 120.f);
        return;
    }
    files();
    lights();
    diaries();
    on_foot_in_the_road();
    beside_a_van();
    round_a_wreck();
    out_cases(quick);
    handed_over();
    ambulance();
    sirens();
    bus_day();
    smooth();
    same_again();
    one_life();
    danger();
    market();
    rain();
    she_among_them();
    feet_on_the_ground(quick ? 4.f : 16.f);
    speed_test();
    rush(quick ? 10.f : 120.f);
}
}
