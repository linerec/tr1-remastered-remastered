// Where the gallery's pieces stand and what its things know, for one picture. Shared by the game and the offline viewer.
struct MuseumScene {
    MuseumPass pass;
    struct Known { float unseen = 0; bool seen = false; } known[museum::kThings];
    float last = -1, warm[museum::kThings] = {};

    static int lod(float d) { return d < 1500 ? 0 : d < 4300 ? 1 : 2; }
    // blend: 0 solid, 1 the evening over the room, 2 glass. head: hers, in the level.
    void draw(const museum::State& s, const float* rows, const float* proj, kit::V3 head, museum::Ear ear, void (*blend)(int)) {
        using namespace museum;
        const V3 eye{rows[3], rows[7], rows[11]};
        const float dt = last < 0 ? .016f : (std::max)(0.f, (std::min)(.1f, s.time - last));
        last = s.time;
        pass.time = s.time;
        const auto inside = [&](V3 p, float r) {         // in the picture, with r of margin
            const V3 e = p - eye;
            const float x = rows[0] * e.x + rows[1] * e.y + rows[2] * e.z, y = rows[4] * e.x + rows[5] * e.y + rows[6] * e.z,
                        z = -(rows[8] * e.x + rows[9] * e.y + rows[10] * e.z);
            return z > -r && std::abs(x) * proj[0] < z + r * (1 + proj[0]) && std::abs(y) * proj[5] < z + r * (1 + proj[5]);
        };
        // The lamps: the stand that waits is the brightest thing in the room.
        const auto counter = frame({39.5f * 1024, kFloor, 42.02f * 1024}, South);
        for (int k = 0; k < Regions; ++k) {
            const museum::Spot at = region_spot(k);
            const Mat m = frame({at.x, kFloor, at.z}, at.side);
            if (s.stand[k] == Next || s.stand[k] == Filled) {
                const float p = s.stand[k] == Next ? 27.f + .8f * std::sin(s.time * .7f) : 13.f;
                pass.light(m({0, 2262, 22}), 5200, p, p * .73f, p * .40f);
            }
            pass.tread(at.x, at.z, at.side == East || at.side == West ? 185.f : 215.f, at.side == East || at.side == West ? 215.f : 185.f);
        }
        pass.light({39.5f * 1024, kFloor - 2700, 42.4f * 1024}, 5600, 3.4f, 2.7f, 1.95f);
        if (s.table) pass.light(table()({0, 620, 40}), 2600, 1.6f, 1.45f, 1.1f);
        pass.tread(39.5f * 1024, 42.02f * 1024, 186, 1905);
        int close = -1;                                  // whichever of the old things she stands before gets a little light of its own
        float best = 1500;
        for (int k = 0; k < kThings; ++k) {
            const museum::Spot at = thing_spot(k);
            const float d = std::hypot(at.x - head.x, at.z - head.z);
            if (d < best) best = d, close = k;
        }
        for (int k = 0; k < kThings; ++k) {
            const float to = k == close ? (std::min)(1.f, (1500 - best) / 500) : 0.f;
            warm[k] += (to - warm[k]) * (1 - std::exp(-dt * 2.6f));
            if (warm[k] < .02f) continue;
            const museum::Spot at = thing_spot(k);
            const float p = warm[k] * 1.25f;
            pass.light(frame({at.x, kFloor - at.top, at.z}, at.side)({-120, 560, 330}), 1500, p, p * .84f, p * .6f);
        }
        for (int k = 0; k < kThings; ++k) {
            const museum::Spot at = thing_spot(k);
            if (at.side == North) pass.tread(at.x, at.z, 215, 185);
        }
        pass.set(rows, proj, s.even);
        blend(1);
        pass.evening(1);
        blend(0);

        const auto stand = [&](int kindOf, const Mat& m, float dist) { pass.piece(pass.part[lod(dist)][kindOf], m); };
        const auto plate = [&](int n, const Mat& m, float y, float z) {
            const Mat q = m * kit::move({0, y, z});
            pass.piece(pass.part[0][Plate], q);
            pass.piece(pass.label[n], q, 1, 0);
        };
        struct Pane { float dist; const MuseumPass::Range* range; Mat at; float glow; int sheet; };
        Pane panes[Regions + 4 * kThings];
        int count = 0;
        const auto later = [&](const MuseumPass::Range& r, const Mat& m, float glow = 1, int sheet = 0) {
            if (r.count && count < int(sizeof panes / sizeof *panes)) panes[count++] = {kit::length(m.t - eye), &r, m, glow, sheet};
        };
        g.BindTexture(0x8C1A, pass.papers);
        V3 next = {kX1, kFloor - 500, 43 * 1024};
        for (int k = 0; k < Regions; ++k) if (s.stand[k] == Next) { const museum::Spot at = region_spot(k); next = {at.x, kFloor - 500, at.z}; break; }
        for (int k = 0; k < Regions; ++k) {
            const museum::Spot at = region_spot(k);
            const Mat m = frame({at.x, kFloor, at.z}, at.side);
            const V3 mid = m({0, 900, 0});
            if (!inside(mid, 1500)) continue;
            const float dist = kit::length(mid - eye);
            stand(Stand, m, dist);
            stand(Arm, m * kit::move({0, 2262, -236}), dist);
            stand(Frame, m * kit::move({0, kPaintY, -236}), dist);
            plate(k, m, 262, 186);
            if (s.stand[k] == Sheeted && !(k == Venice && s.ticket)) { stand(Dust, m, dist); continue; }
            stand(Case, m, dist);
            later(pass.part[0][CaseGlass], m);
            if (s.stand[k] == Filled) {
                // It settles into its place the moment she lets go of it.
                const float t = s.laid[k] > 0 ? (std::max)(0.f, (std::min)(1.f, (s.time - s.laid[k]) / .8f)) : 1.f;
                const Mat up = m * kit::move({0, kStand + 3 + 46 * (1 - t) * (1 - t), 0});
                pass.piece(pass.relics[lod(dist)][k][k == Venice], up, .5f + .5f * std::sin(s.time * .9f) * std::abs(std::sin(s.time * .9f)));
                if (k == Wall) pass.piece(pass.relics[0][k][1], up, 2.3f, pass.hidden, 2);
                else if (k != Venice) later(pass.relics[lod(dist)][k][1], up);
            } else if (k == Venice && s.ticket) pass.piece(pass.relics[lod(dist)][k][0], m * kit::move({0, kStand + 3, 0}));
        }
        if (inside(counter.t, 2300)) {
            pass.piece(pass.part[lod((std::max)(0.f, kit::length(counter.t - eye) - 1500))][Counter], counter);
        }
        const Mat bench = table() * kit::move({0, -391, 0});
        if (inside(bench.t, 800)) {
            pass.piece(pass.part[lod(kit::length(bench.t - eye))][Bench], bench);
            pass.piece(pass.part[0][BenchGlass], bench, s.table ? 1.35f : .10f);
        }
        for (int k = 0; k < kThings; ++k) {
            const museum::Spot at = thing_spot(k);
            const museum::Thing& t = museum::thing(k);
            const Mat foot = frame({at.x, kFloor, at.z}, at.side), m = foot * kit::move({0, at.top, 0});
            const V3 mid = m({0, t.h * .5f, 0});
            const float dist = kit::length(mid - eye);
            const bool here = inside(mid, (std::max)(t.w, t.h) * .5f + 60);
            auto& q = known[k];
            q.seen = here;
            q.unseen = here ? 0 : q.unseen + dt;
            museum::Look look;
            const auto own = [&](V3 p) {                 // the level's -> the thing's own
                const V3 d = p - m.t;
                return V3{m.m[0][0] * d.x + m.m[1][0] * d.y + m.m[2][0] * d.z, m.m[0][1] * d.x + m.m[1][1] * d.y + m.m[2][1] * d.z,
                    m.m[0][2] * d.x + m.m[1][2] * d.y + m.m[2][2] * d.z};
            };
            look.time = s.time; look.dt = dt; look.her = own(head); look.eye = own(eye);
            look.away = std::sqrt((head.x - m.t.x) * (head.x - m.t.x) + (head.z - m.t.z) * (head.z - m.t.z));
            look.seen = here; look.unseen = q.unseen; look.used = s.used[k] > 0 ? s.time - s.used[k] : 1e9f; look.uses = s.uses[k];
            look.visits = s.visits; look.hour = s.hour; look.next = kit::unit(own(next)); look.korean = s.korean; look.ear = ear;
            museum::Pose pose[kParts];
            t.pose(look, pose);
            if (at.side == North) {
                if (!inside(foot({0, 500, 0}), 1300)) continue;
                if (at.top == kStand) stand(Stand, foot, dist);
                else pass.piece(pass.part[lod(dist)][Base], foot * kit::scale(t.w + 90, at.top, t.d + 90));
                plate(Regions + k, foot, at.top == kStand ? 262.f : (std::max)(48.f, at.top * .5f), at.top == kStand ? 186.f : t.d * .5f + 46);
            } else if (inside(foot({0, 300, 0}), 500)) plate(Regions + k, foot, 356, 205);
            if (!here) continue;
            const int l = lod(dist);
            for (int p = 0; p < t.parts; ++p) {
                if (!pose[p].shown) continue;
                const Mat w = m * pose[p].at;
                const auto& r = pass.things[l][k][p];
                if (!r.count) continue;
                if (pass.clear[l][k][p]) later(r, w, pose[p].glow, pass.layer[k]);
                else pass.piece(r, w, pose[p].glow, pass.layer[k]);
            }
        }
        if (pass.canvases) {
            g.BindTexture(0x8C1A, pass.canvases);
            for (int k = 0; k < Regions; ++k) {
                const museum::Spot at = region_spot(k);
                const Mat m = frame({at.x, kFloor, at.z}, at.side) * kit::move({0, kPaintY, -236});
                if (inside(m.t, 900)) pass.piece(pass.part[0][Canvas], m, 1, k, 1);
            }
            g.BindTexture(0x8C1A, pass.papers);
        }
        std::sort(panes, panes + count, [](const Pane& x, const Pane& y) { return x.dist > y.dist; });
        blend(2);
        for (int k = 0; k < count; ++k) pass.piece(*panes[k].range, panes[k].at, panes[k].glow, panes[k].sheet);
        blend(3);
    }
};
