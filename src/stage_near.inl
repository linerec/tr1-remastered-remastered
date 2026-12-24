// The rooms of the stages next to a level (stages.h) as far as they lie near the hall they share, in the level's own
// frame: with them the lattice and the air's volume come out the same on both sides of the hall, whichever of the two
// stages is live, and reach some way into the other one. Included from rock.cpp before load_level.
struct NearCorner { int x, y, z; uint8_t cls; int8_t n[3]; uint8_t kind, wall; };
struct NearRooms {
    std::vector<FogRoom> rooms;
    std::vector<NearCorner> corners;
    int lo[3] = {INT_MAX, INT_MAX, INT_MAX}, hi[3] = {INT_MIN, INT_MIN, INT_MIN};
};
constexpr int kNearSectors = 12;               // so far round the hall
bool load_level(int number, Level& L, bool bare);

stages::Rect near_rect(const stages::Join& j) {   // the hall and its mouths, in the earlier stage's sectors
    stages::Rect r = j.on;
    for (const stages::Rect& q : {j.back, j.mouth_on, j.mouth_in}) {
        r.x0 = min(r.x0, q.x0); r.z0 = min(r.z0, q.z0);
        r.x1 = max(r.x1, q.x1); r.z1 = max(r.z1, q.z1);
    }
    return r;
}
FogRoom near_room(const FogRoom& a, const stages::Way& w) {
    FogRoom b;
    b.ambient = a.ambient;
    b.flags = a.flags;
    b.snx = w.k & 1 ? a.snz : a.snx;
    b.snz = w.k & 1 ? a.snx : a.snz;
    b.sec.assign(static_cast<size_t>(b.snx) * b.snz, FogSector{255, 255, -127, -127});
    auto sector = [&](int sx, int sz, int32_t* p) {
        p[0] = a.rx + sx * 1024 + 512, p[1] = 0, p[2] = a.rz + sz * 1024 + 512;
        w.point(p);
        p[0] -= 512, p[2] -= 512;
    };
    int32_t p[3], q[3];
    sector(0, 0, p);
    sector(a.snx - 1, a.snz - 1, q);
    b.rx = min(p[0], q[0]);
    b.rz = min(p[2], q[2]);
    for (int sx = 0; sx < a.snx; ++sx)
        for (int sz = 0; sz < a.snz; ++sz) {
            FogSector s = a.sec[static_cast<size_t>(sz) + static_cast<size_t>(sx) * a.snz];
            if (s.floor == -127) continue;
            const int f = s.floor + w.y / 256, c = s.ceil + w.y / 256;
            if (f < -126 || f > 127 || c < -128 || c > 127) continue;
            s.floor = static_cast<int8_t>(f);
            s.ceil = static_cast<int8_t>(c);
            if (s.below != 255) s.below = 254;                             // (a number of the other stage)
            if (s.above != 255) s.above = 254;
            sector(sx, sz, p);
            b.sec[static_cast<size_t>((p[2] - b.rz) / 1024) + static_cast<size_t>((p[0] - b.rx) / 1024) * b.snz] = s;
        }
    for (FogLight l : a.lights) {
        int32_t v[3] = {l.x, l.y, l.z};
        w.point(v);
        l.x = v[0], l.y = v[1], l.z = v[2];
        b.lights.push_back(l);
    }
    return b;
}

void near_rooms(int level, NearRooms& to) {
    if (!stages::joined()) return;
    for (const stages::Join& j : stages::k_joins) {
        if (j.cut || (j.from != level && j.to != level)) continue;
        const bool on = j.from == level;       // `level` is the earlier one: the other comes back into its frame
        auto o = std::make_unique<Level>();
        if (!load_level(on ? j.to : j.from, *o, true)) continue;
        const stages::Way w = on ? stages::Way::back(j) : stages::Way::on(j);
        const stages::Rect r = near_rect(j);
        // the region in the other stage's own frame
        int32_t a[3] = {(r.x0 - kNearSectors) * 1024, 0, (r.z0 - kNearSectors) * 1024};
        int32_t b[3] = {(r.x1 + 1 + kNearSectors) * 1024, 0, (r.z1 + 1 + kNearSectors) * 1024};
        if (on) stages::Way::on(j).point(a), stages::Way::on(j).point(b);
        const int x0 = min(a[0], b[0]), x1 = max(a[0], b[0]), z0 = min(a[2], b[2]), z1 = max(a[2], b[2]);
        std::vector<const FogRoom*> taken;
        for (const FogRoom& R : o->fog_rooms) {
            if (R.rx + 1024 >= x1 || R.rx + (R.snx - 1) * 1024 <= x0 || R.rz + 1024 >= z1 || R.rz + (R.snz - 1) * 1024 <= z0) continue;
            taken.push_back(&R);
            to.rooms.push_back(near_room(R, w));
            for (const Level::Corner& c : o->corners) {
                if (c.kind != 1 || c.n[1] >= -88) continue;                // a snow floor's corner, inside the room?
                const int cz = static_cast<int>(c.cell / (static_cast<uint32_t>(o->nx) * o->ny)), cx = static_cast<int>(c.cell % o->nx);
                const int x = o->x0 + cx * 1024, z = o->z0 + cz * 1024;
                if (x <= R.rx + 1024 || x >= R.rx + (R.snx - 1) * 1024 || z <= R.rz + 1024 || z >= R.rz + (R.snz - 1) * 1024) continue;
                to.rooms.back().snow = true;
                break;
            }
        }
        for (const Level::Corner& c : o->corners) {
            const int cz = static_cast<int>(c.cell / (static_cast<uint32_t>(o->nx) * o->ny));
            const int cy = static_cast<int>(c.cell / o->nx) % o->ny, cx = static_cast<int>(c.cell % o->nx);
            int32_t p[3] = {o->x0 + cx * 1024, o->y0 + cy * 256, o->z0 + cz * 1024};
            if (p[0] < x0 || p[0] > x1 || p[2] < z0 || p[2] > z1) continue;
            bool ours = false;
            for (const FogRoom* R : taken)
                ours = ours || (p[0] >= R->rx && p[0] <= R->rx + R->snx * 1024 && p[2] >= R->rz && p[2] <= R->rz + R->snz * 1024);
            if (!ours) continue;
            int32_t n[3] = {c.n[0], c.n[1], c.n[2]};
            w.point(p);
            w.direction(n);
            to.corners.push_back({p[0], p[1], p[2], c.cls, {static_cast<int8_t>(n[0]), static_cast<int8_t>(n[1]), static_cast<int8_t>(n[2])},
                                  c.kind, c.wall});
            for (int i = 0; i < 3; ++i) to.lo[i] = min(to.lo[i], p[i]), to.hi[i] = max(to.hi[i], p[i]);
        }
    }
}

// The edge along which one stage's hall ends and the other stage goes on: no shape and no snow there. The shapes come
// from noise in each stage's own places, so they would not meet and the edge would show gaps.
void near_edges(Level& L) {
    if (!stages::joined()) return;
    for (const stages::Join& j : stages::k_joins) {
        if (j.cut || (j.from != L.number && j.to != L.number)) continue;
        const stages::Rect& m = j.by_to ? j.mouth_in : j.mouth_on;
        const stages::Rect& h = j.by_to ? j.on : j.back;                   // (that way lies the hall)
        const int hx = h.x0 + h.x1, hz = h.z0 + h.z1, mx = m.x0 + m.x1, mz = m.z0 + m.z1;
        int x0 = m.x0, x1 = m.x1 + 1, z0 = m.z0, z1 = m.z1 + 1;
        if (abs(hx - mx) - (m.x1 - m.x0) > abs(hz - mz) - (m.z1 - m.z0)) x0 = x1 = hx < mx ? m.x0 : m.x1 + 1;
        else z0 = z1 = hz < mz ? m.z0 : m.z1 + 1;
        for (int x = x0; x <= x1; ++x)
            for (int z = z0; z <= z1; ++z) {
                int32_t p[3] = {x * 1024, 0, z * 1024};
                if (j.to == L.number) stages::Way::on(j).point(p);
                const int cx = (p[0] - L.x0) / 1024, cz = (p[2] - L.z0) / 1024;
                if (cx < 0 || cz < 0 || cx >= L.nx || cz >= L.nz) continue;
                for (int cy = 0; cy < L.ny; ++cy) {
                    const size_t c = (static_cast<size_t>(cx) + L.nx * (static_cast<size_t>(cy) + static_cast<size_t>(L.ny) * cz)) * 4;
                    L.weight[c + 3] = 0;
                    L.snow[c] = L.snow[c + 1] = 0;
                }
            }
    }
}
