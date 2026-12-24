// two_mod_test.cpp: places in the live level for a trial, found by the engine's own floor, and how she gets there. In the game
// that is on (engine.h).

struct Ground { int floor, ceiling; bool ok; };
// The floor and ceiling at a place as the engine gives them; the two things GetHeight leaves behind are put back.
static Ground ground(int x, int y, int z, int room) {
    auto& type = *reinterpret_cast<int32_t*>(g_base + now::RVA_HEIGHT_TYPE);
    auto& trigger = *reinterpret_cast<void**>(g_base + now::RVA_TRIGGER_INDEX);
    const int32_t t = type;
    void* const g = trigger;
    int16_t r = static_cast<int16_t>(room);
    void* const f = reinterpret_cast<::tr1::GetFloorFnT>(g_base + now::RVA_GET_FLOOR)(x, y, z, &r);
    Ground o = {now::NO_HEIGHT, now::NO_HEIGHT, false};
    if (f) {
        o.floor = reinterpret_cast<::tr1::GetHeightFnT>(g_base + now::RVA_GET_HEIGHT)(f, x, y, z);
        o.ceiling = reinterpret_cast<::tr1::GetHeightFnT>(g_base + now::RVA_GET_CEILING)(f, x, y, z);
        o.ok = o.floor != now::NO_HEIGHT;
    }
    type = t, trigger = g;
    return o;
}

struct Place { int x = 0, y = 0, z = 0, room = -1, yaw = 0, length = 0; bool ok() const { return room >= 0; } };
static int room_count() { return *reinterpret_cast<int16_t*>(g_base + now::RVA_ROOM_COUNT); }
static uint8_t* room_at(int r) { return now::rooms() + r * now::ROOM_SIZE; }
static uint8_t* items_at(int n) { return *reinterpret_cast<uint8_t**>(g_base + now::RVA_ITEMS_PTR) + n * now::ITEM_STRIDE; }
static int item_count() { return *reinterpret_cast<int32_t*>(eng::Rva{0x3F06C8, TWO_ITEM_COUNT}.at()); }

// Calls f(room, xi, zi, sector) for every sector of every dry room in use until it says true.
template <class F> static void each_sector(F f) {
    std::vector<char> twin(static_cast<size_t>(room_count()), 0);
    for (int r = 0; r < room_count(); ++r) {
        const int t = at<int16_t>(room_at(r), now::ROOM_FLIPPED);
        if (t >= 0 && t < room_count()) twin[t] = 1;
    }
    for (int r = 0; r < room_count(); ++r) {
        uint8_t* const R = room_at(r);
        if (twin[r] || (at<uint16_t>(R, now::ROOM_FLAGS) & 1)) continue;
        const int nx = at<int16_t>(R, now::ROOM_NX), nz = at<int16_t>(R, now::ROOM_NZ);
        for (int xi = 1; xi < nx - 1; ++xi)
            for (int zi = 1; zi < nz - 1; ++zi)
                if (f(r, xi, zi, at<uint8_t*>(R, now::ROOM_SECTORS) + (xi * nz + zi) * now::SECTOR_STRIDE)) return;
    }
}
// Some stages of the second game have no ground below a height (its sequence says so: the Floating Islands): who comes there is dead.
static bool deadly(int floor) {
    const int16_t depth = eng::two() ? *reinterpret_cast<int16_t*>(eng::state().base + 0x15F20C) : int16_t(0);
    return depth && floor * 256 >= depth;
}
static bool plain(const uint8_t* s, int floor) {             // level, nothing on it, room to jump
    return !deadly(floor) && static_cast<int8_t>(s[now::SECTOR_FLOOR]) == floor && s[now::SECTOR_PIT] == 255 && at<uint16_t>(const_cast<uint8_t*>(s), now::SECTOR_FD_INDEX) == 0 &&
           (s[now::SECTOR_SKY] != 255 || floor - static_cast<int8_t>(s[now::SECTOR_CEILING]) >= 6);
}
// The longest level strip, three sectors wide, in one room not among `not_`: its beginning, looking along it.
static Place strip(const std::vector<int>& not_ = {}) {
    Place best;
    each_sector([&](int r, int xi, int zi, const uint8_t* s) {
        uint8_t* const R = room_at(r);
        const int nx = at<int16_t>(R, now::ROOM_NX), nz = at<int16_t>(R, now::ROOM_NZ), floor = static_cast<int8_t>(s[now::SECTOR_FLOOR]);
        if (floor == now::SECTOR_WALL || std::find(not_.begin(), not_.end(), r) != not_.end()) return false;
        for (int d = 0; d < 2; ++d) {                        // 0: along +z, 1: along +x
            int n = 0;
            for (;; ++n) {
                bool ok = true;
                for (int w = -1; w <= 1 && ok; ++w) {
                    const int a = xi + (d ? n : w), b = zi + (d ? w : n);
                    ok = a > 0 && b > 0 && a < nx - 1 && b < nz - 1 && plain(at<uint8_t*>(R, now::ROOM_SECTORS) + (a * nz + b) * now::SECTOR_STRIDE, floor);
                }
                if (!ok) break;
            }
            if (n > best.length) {
                best.length = n, best.room = r, best.yaw = d ? 0x4000 : 0, best.y = floor * 256;
                best.x = at<int32_t>(R, now::ROOM_X) + xi * 1024 + 512, best.z = at<int32_t>(R, now::ROOM_Z) + zi * 1024 + 512;
            }
        }
        return best.length >= 10;
    });
    return best;
}
// A floor with a wall of `lo` to `hi` clicks before it, level on top, with headroom above; she looks at the wall.
static Place step(int lo, int hi) {
    Place p;
    each_sector([&](int r, int xi, int zi, const uint8_t* s) {
        const int floor = static_cast<int8_t>(s[now::SECTOR_FLOOR]) * 256;
        if (floor == now::SECTOR_WALL * 256 || !plain(s, floor / 256)) return false;
        const int x = at<int32_t>(room_at(r), now::ROOM_X) + xi * 1024 + 512, z = at<int32_t>(room_at(r), now::ROOM_Z) + zi * 1024 + 512;
        for (int d = 0; d < 4; ++d) {
            const int dx = d == 1 ? 1024 : d == 3 ? -1024 : 0, dz = d == 0 ? 1024 : d == 2 ? -1024 : 0;
            const Ground back = ground(x - dx, floor - 300, z - dz, r), a = ground(x + dx, floor - hi * 256 - 300, z + dz, r);
            const Ground side = ground(x + dx + 300, floor - hi * 256 - 300, z + dz + 300, r), here = ground(x, floor - 300, z, r);
            const int up = (floor - a.floor) / 256;
            if (!a.ok || !back.ok || back.floor != floor || a.floor != side.floor || (floor - a.floor) % 256 || up < lo || up > hi) continue;
            if (a.floor - a.ceiling < 1024 || floor - here.ceiling < hi * 256 + 1024) continue;
            p = {x, floor, z, r, d * 0x4000, up};
            return true;
        }
        return false;
    });
    return p;
}
// A slope too steep to stand on.
static Place slope() {
    Place p;
    each_sector([&](int r, int xi, int zi, const uint8_t* s) {
        const uint16_t fd = at<uint16_t>(const_cast<uint8_t*>(s), now::SECTOR_FD_INDEX);
        if (!fd || s[now::SECTOR_PIT] != 255) return false;
        const uint16_t* const e = *reinterpret_cast<uint16_t**>(g_base + now::RVA_FLOOR_DATA) + fd;
        if ((e[0] & 0x1F) != 2 || !(e[0] & 0x8000)) return false;
        const int tx = static_cast<int8_t>(e[1] & 0xFF), tz = static_cast<int8_t>(e[1] >> 8);
        if (std::abs(tx) < 3 && std::abs(tz) < 3) return false;
        const int x = at<int32_t>(room_at(r), now::ROOM_X) + xi * 1024 + 512, z = at<int32_t>(room_at(r), now::ROOM_Z) + zi * 1024 + 512;
        const Ground g = ground(x, static_cast<int8_t>(s[now::SECTOR_FLOOR]) * 256 - 512, z, r);
        if (!g.ok || g.floor - g.ceiling < 1024 || deadly(g.floor / 256)) return false;
        p = {x, g.floor, z, r, 0, 0};
        return true;
    });
    return p;
}

static void item_to(int n, const Place& p) {
    uint8_t* const it = items_at(n);
    if (at<int16_t>(it, now::ITEM_ROOM) != p.room)
        reinterpret_cast<void (*)(int16_t, int16_t)>(g_base + now::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>(n), static_cast<int16_t>(p.room));
    at<int32_t>(it, now::ITEM_POS_X) = p.x, at<int32_t>(it, now::ITEM_POS_Y) = p.y, at<int32_t>(it, now::ITEM_POS_Z) = p.z;
}
// She stands there, well, with empty hands, nothing held, the mods as they were before the trial: all off.
static void stand(const Place& p) {
    g_safe = true;
    all_mods(false);
    modern(false);
    g_keys = 0, g_axes[0] = g_axes[1] = 0, g_view = -1;
    uint8_t* const it = lara();
    item_to(static_cast<int>((it - items_at(0)) / now::ITEM_STRIDE), p);
    f16(now::ITEM_ROT_X) = 0, f16(now::ITEM_ROT_Y) = static_cast<int16_t>(p.yaw), at<int16_t>(it, 0x68) = 0;
    const uint8_t* const an = *reinterpret_cast<uint8_t**>(g_base + now::RVA_ANIMS_PTR) + now::ANIM_STOP * now::ANIM_STRIDE;
    f16(now::ITEM_STATE) = f16(now::ITEM_GOAL) = now::ST_STOP;
    f16(now::ITEM_ANIM) = now::ANIM_STOP, f16(now::ITEM_FRAME) = *reinterpret_cast<const int16_t*>(an + now::ANIM_FIRST_FRAME);
    f16(now::ITEM_SPEED) = f16(now::ITEM_FALL_SPEED) = 0;
    f16(now::ITEM_FLAGS) = static_cast<int16_t>(f16(now::ITEM_FLAGS) & ~now::ITEM_AIRBORNE);
    f16(now::ITEM_HITPOINTS) = now::LARA_MAX_HITPOINTS;
    i16(now::INFO_WATER_STATUS) = 0;
    i16(0x1A) = 0;                                           // (how long she has been dead)
    if (i16(now::INFO_GUN_STATUS) == 1) i16(now::INFO_GUN_STATUS) = 0;
    run(2);
}
static double gone(const Place& p) { const double x = double(pos()[0]) - p.x, z = double(pos()[2]) - p.z; return sqrt(x * x + z * z); }
static int turn(int a, int b) { return static_cast<int16_t>(a - b); }                // the shorter way from b to a, 65536 a circle
