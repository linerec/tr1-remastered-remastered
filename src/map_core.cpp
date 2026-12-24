// The explored-area map: data, sight rays, file format, drawing. See map_core.h.
#define NOMINMAX   // (windows.h, through game_tr1.h, would turn std::min / std::max into macros)
#include "map_core.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <queue>

#include "engine.h"

namespace trmap {
namespace tr1 = trmod::both;

namespace {

constexpr double kPi = 3.14159265358979323846;

template <class T> T rd(const uint8_t* p, size_t off) {
    T v;
    memcpy(&v, p + off, sizeof(T));
    return v;
}
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// The sector of room R at world (x, z), clamped into the grid the way GetFloor clamps it: the edge rows (walls and
// openings) only from their inner side.
int engine_index(const Room& R, int x, int z) {
    int zi = (z - R.z) >> 10, xi = (x - R.x) >> 10;
    const int inner_hi = R.nx - 2 >= 1 ? R.nx - 2 : 1;
    if (zi <= 0) {
        zi = 0;
        xi = clampi(xi, 1, inner_hi);
    } else if (zi >= R.nz - 1) {
        zi = R.nz - 1;
        xi = clampi(xi, 1, inner_hi);
    } else {
        xi = clampi(xi, 0, R.nx - 1);
    }
    return clampi(zi, 0, R.nz - 1) + clampi(xi, 0, R.nx - 1) * R.nz;
}

// The sector of room R at world (x, z), just kept inside the grid (going up or down through a floor or ceiling).
int plain_index(const Room& R, int x, int z) {
    return clampi((z - R.z) >> 10, 0, R.nz - 1) + clampi((x - R.x) >> 10, 0, R.nx - 1) * R.nz;
}

}  // namespace

#include "map_home.inl"
#include "map_route.inl"

bool read_rooms(const uint8_t* rooms, int count, const uint16_t* fd, Level* out) {
    if (!rooms || !fd || count <= 0 || count > tr1::MAX_ROOMS_SANITY) return false;
    std::vector<Room> next(static_cast<size_t>(count));
    std::vector<uint8_t> twin(static_cast<size_t>(count), 0);
    bool city = false;
    for (int i = 0; i < count; ++i) {
        const int16_t f = rd<int16_t>(rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE, tr1::ROOM_FLIPPED);
        if (f >= 0 && f < count) twin[f] = 1;
    }
    for (int i = 0; i < count; ++i) {
        const uint8_t* r = rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE;
        Room& R = next[i];
        R.x = rd<int32_t>(r, tr1::ROOM_X);
        R.z = rd<int32_t>(r, tr1::ROOM_Z);
        R.nz = rd<int16_t>(r, tr1::ROOM_NZ);
        R.nx = rd<int16_t>(r, tr1::ROOM_NX);
        if (R.nx < 1 || R.nz < 1) return false;
        R.open = (rd<uint16_t>(r, tr1::ROOM_FLAGS) & 0x100) != 0;
        if (R.nx > 256 || R.nz > 256) {     // Kingsmere: its ground is not in the sectors, and no map of rooms can show it.
            city = true;
            R.nx = R.nz = 1;                // One shut sector in its corner, so that the map of all the others is there.
            R.water = false;
            R.floor.assign(1, -127);
            R.ceil.assign(1, -127);
            R.tilt_x.assign(1, 0);
            R.tilt_z.assign(1, 0);
            R.pit.assign(1, kNoRoom);
            R.sky.assign(1, kNoRoom);
            R.door.assign(1, -1);
            R.seen.assign(1, 0);
            continue;
        }
        R.water = (rd<uint16_t>(r, tr1::ROOM_FLAGS) & 1) != 0;
        R.twin = twin[i] != 0;
        const uint8_t* sec = rd<const uint8_t*>(r, tr1::ROOM_SECTORS);
        if (!sec) return false;
        const int n = R.sectors();
        R.floor.resize(n);
        R.ceil.resize(n);
        R.tilt_x.assign(n, 0);
        R.tilt_z.assign(n, 0);
        R.pit.resize(n);
        R.sky.resize(n);
        R.door.assign(n, -1);
        for (int k = 0; k < n; ++k) {
            const uint8_t* s = sec + static_cast<size_t>(k) * tr1::SECTOR_STRIDE;
            R.floor[k] = rd<int8_t>(s, tr1::SECTOR_FLOOR);
            R.ceil[k] = rd<int8_t>(s, tr1::SECTOR_CEILING);
            R.pit[k] = rd<uint8_t>(s, tr1::SECTOR_PIT);
            R.sky[k] = rd<uint8_t>(s, tr1::SECTOR_SKY);
            const uint16_t fdi = rd<uint16_t>(s, tr1::SECTOR_FD_INDEX);
            if (!fdi) continue;
            // The slope, as GetHeight finds it (it steps over openings and roof slopes).
            const uint16_t* q = fd + fdi;
            for (int guard = 0; guard < 8; ++guard) {
                const uint16_t e = q[0];
                const int type = e & 0xFF;
                if (type == 2) {
                    R.tilt_x[k] = static_cast<int8_t>(q[1] & 0xFF);
                    R.tilt_z[k] = static_cast<int8_t>(q[1] >> 8);
                }
                if ((type != 1 && type != 2 && type != 3) || (e & 0x8000)) break;
                q += 2;
            }
            // The opening, as GetFloor finds it: [floor slope] [roof slope] then the door entry.
            uint16_t t = fd[fdi];
            const uint16_t* p = fd + fdi + 1;
            if (t == 2) { t = p[1]; p += 2; }
            if (t == 3) { t = p[1]; p += 2; }
            if ((t & 0xFF) == 1 && p[0] != 0xFF && p[0] < count) R.door[k] = static_cast<int16_t>(p[0]);
        }
        const bool keep = static_cast<size_t>(i) < out->rooms.size() && out->rooms[i].nx == R.nx &&
                          out->rooms[i].nz == R.nz && out->rooms[i].seen.size() == static_cast<size_t>(n);
        if (keep && out->rooms[i].x==R.x && out->rooms[i].z==R.z)
            R.lanes=out->rooms[i].lanes;
        if (keep) R.seen = out->rooms[i].seen;
        else R.seen.assign(n, 0);
    }
    // Door checks regularly re-read every room. Reuse the street plan if
    // only discovery, lights or other non-geographic data have changed.
    if (out->number == 0) {
        if (out->plan.rows.empty() || next.size()!=out->rooms.size() ||
            !std::equal(next.begin(),next.end(),out->rooms.begin(),[](const Room& a,const Room& b) {
                return a.x==b.x && a.z==b.z && a.nx==b.nx && a.nz==b.nz && a.twin==b.twin &&
                       a.water==b.water && a.floor==b.floor && a.pit==b.pit && a.door==b.door;
            })) out->plan=make_plan(next);
        out->plan.city=city;
    } else out->plan={};
    out->rooms.swap(next);
    return true;
}

uint32_t level_hash(const Level& L) {
    uint32_t sum = 0;
    for (const Room& R : L.rooms) {
        uint32_t h = 2166136261u;
        for (int v : {R.x, R.z, R.nx, R.nz}) {
            for (int b = 0; b < 4; ++b) {
                h ^= static_cast<uint32_t>(v >> (8 * b)) & 0xFF;
                h *= 16777619u;
            }
        }
        sum += h;   // a sum: the same whichever index a flip-map pair's halves sit at
    }
    uint32_t h = sum ^ (static_cast<uint32_t>(L.rooms.size()) * 2654435761u);
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

uint32_t geometry_sig(const Level& L) {
    uint32_t h = 2166136261u;
    auto mix = [&](const void* p, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= 16777619u;
        }
    };
    for (const Room& R : L.rooms) {
        mix(R.floor.data(), R.floor.size());
        mix(R.ceil.data(), R.ceil.size());
        mix(R.pit.data(), R.pit.size());
        mix(R.sky.data(), R.sky.size());
        mix(R.door.data(), R.door.size() * sizeof(int16_t));
    }
    return h;
}

int floor_y(const Room& r, int idx, int fx, int fz) {
    int h = r.floor[idx] * kClick;
    const int tx = r.tilt_x[idx], tz = r.tilt_z[idx];
    fx &= 1023;
    fz &= 1023;
    // As GetHeight: each slope adds from 0 at its high edge.
    h += tz < 0 ? -((fz * tz) >> 2) : (((1023 - fz) * tz) >> 2);
    h += tx < 0 ? -((fx * tx) >> 2) : (((1023 - fx) * tx) >> 2);
    return h;
}

bool locate(const Level& L, int x, int y, int z, int* room, int* idx) {
    const int n = static_cast<int>(L.rooms.size());
    int r = *room;
    if (r < 0 || r >= n) return false;
    int k = 0;
    for (int hops = 0;; ++hops) {
        const Room& R = L.rooms[r];
        if (R.sectors() <= 0) return false;
        k = engine_index(R, x, z);
        const int d = R.door[k];
        if (d < 0 || d >= n || hops >= 64) break;
        r = d;
    }
    const Room* R = &L.rooms[r];
    if (y < R->floor[k] * kClick) {
        for (int g = 0; g < 64 && y < R->ceil[k] * kClick && R->sky[k] != kNoRoom && R->sky[k] < n; ++g) {
            r = R->sky[k];
            R = &L.rooms[r];
            k = plain_index(*R, x, z);
        }
    } else {
        for (int g = 0; g < 64 && R->pit[k] != kNoRoom && R->pit[k] < n; ++g) {
            r = R->pit[k];
            R = &L.rooms[r];
            k = plain_index(*R, x, z);
            if (y < R->floor[k] * kClick) break;
        }
    }
    *room = r;
    *idx = k;
    return true;
}

int reveal(Level& L, int x, int y, int z, int room, int radius, std::vector<int>* marked) {
    if (room < 0 || room >= static_cast<int>(L.rooms.size())) return 0;
    const int probe = y - kClick;   // just above her feet: the game's own floor lookups go from her body too
    int r0 = room, k0 = 0;
    if (!locate(L, x, probe, z, &r0, &k0)) return 0;
    // Her eyes (about 700 above her feet), but never above the ceiling over her: swimming through a low tunnel her
    // feet are mid-water and the tunnel ceiling is below where her eyes would be standing.
    int eye = y - 700;
    const int over = L.rooms[r0].ceil[k0] * kClick + 128;
    if (L.rooms[r0].floor[k0] != kWall && eye < over) eye = over < y ? over : y;
    int added = 0;
    for (int a = 0; a < 36; ++a) {
        const double th = a * (2.0 * kPi / 36.0);
        const double sx = std::sin(th), sz = std::cos(th);
        int r = room;
        for (int d = 0; d <= radius; d += kClick) {
            const int px = x + static_cast<int>(std::lround(sx * d));
            const int pz = z + static_cast<int>(std::lround(sz * d));
            int rr = r, k = 0;
            if (!locate(L, px, probe, pz, &rr, &k)) break;
            Room& R = L.rooms[rr];
            if (R.floor[k] == kWall) break;
            r = rr;
            if (!R.seen[k]) {
                R.seen[k] = 1;
                ++added;
                if (marked) marked->push_back(rr * 65536 + k);
            }
            if (floor_y(R, k, px - R.x, pz - R.z) < eye) break;   // a floor above her eyes: its edge, not past it
            if (R.ceil[k] * kClick > eye) break;                  // a ceiling below her eyes
        }
    }
    return added;
}

// ---- markers ----

int mark_kind(int o, int* sub) {
    int k = 0, s = 0;
    if (o >= tr1::O_KEY_HOLE1 && o <= tr1::O_KEY_HOLE1 + 3) {
        k = kMarkKeyhole;
        s = o - tr1::O_KEY_HOLE1;
    } else if (o >= tr1::O_PUZZLE_HOLE1 && o <= tr1::O_PUZZLE_DONE1 + 3) {   // a slot, empty or filled
        k = kMarkPuzzle;
        s = (o - tr1::O_PUZZLE_HOLE1) & 3;
    } else if (o == tr1::O_SWITCH1 || o == tr1::O_SWITCH2) {
        k = kMarkLever;
        s = o - tr1::O_SWITCH1;
    } else if (trmod::eng::two() && (o == ::tr2::O_SWITCH0 || o == ::tr2::O_SMALL_SWITCH1 || o == ::tr2::O_SMALL_SWITCH2)) {
        k = kMarkLever;
    } else if (o >= tr1::O_DOOR1 && o <= tr1::O_DOOR1 + 7) {
        k = kMarkDoor;
    } else if (o == tr1::O_TRAPDOOR1 || o == tr1::O_TRAPDOOR2) {
        k = kMarkHatch;
    }
    if (sub) *sub = s;
    return k;
}

bool mark_shown(const Mark& m) {
    if (!m.found || m.hidden) return false;
    return (m.kind != kMarkDoor && m.kind != kMarkHatch) || m.lock != kLockNone;
}

bool mark_urgent(const Mark& m) {
    if (m.done || !mark_shown(m)) return false;
    if (m.kind == kMarkKeyhole || m.kind == kMarkPuzzle) return m.have;
    return m.kind == kMarkLever && !m.used;
}

bool mark_locked(const Mark& m) {
    return (m.kind == kMarkDoor || m.kind == kMarkHatch) && !m.done && m.lock >= kLockOther;
}

namespace {

// Trigger types (the floor data's trigger entry, bits 8-14) and actions (bits 10-14 of each action word), TR1.
enum { kTrigTrigger = 0, kTrigPad = 1, kTrigSwitch = 2, kTrigKey = 3, kTrigPickup = 4, kTrigHeavy = 5, kTrigAntipad = 6,
       kTrigCombat = 7, kTrigDummy = 8 };
constexpr int kActObject = 0, kActCamera = 1;

// What opens item `target`, from one trigger: its type and (switch, key, pickup) the item that sets it off.
uint8_t lock_of(int type, int ref_object) {
    int sub = 0;
    switch (type) {
        case kTrigTrigger:
        case kTrigPad:
            return kLockWalk;
        case kTrigSwitch:
            return kLockLever;
        case kTrigKey: {
            const int k = mark_kind(ref_object, &sub);
            return k == kMarkKeyhole ? kLockKey : (k == kMarkPuzzle ? kLockPuzzle : kLockOther);
        }
        case kTrigDummy:
            return kLockNone;
        default:
            return kLockOther;
    }
}

// Every trigger in the floor data of every room (the unused flip-map halves too): calls fn(type, ref, target) for each
// object it works on (ref: the item a switch / key / pickup trigger is about, -1 for the others). The entries are read
// as TestTriggers reads them: [door] [floor slope] [roof slope] then the trigger: its setup word, the item word for
// switch / key / pickup triggers, then action words until one with the end bit; a camera action has a second word
// that carries the end bit instead.
template <class Fn> void each_trigger(const uint8_t* rooms, int count, const uint16_t* fd, Fn fn) {
    for (int i = 0; i < count; ++i) {
        const uint8_t* r = rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE;
        const int nz = rd<int16_t>(r, tr1::ROOM_NZ), nx = rd<int16_t>(r, tr1::ROOM_NX);
        const uint8_t* sec = rd<const uint8_t*>(r, tr1::ROOM_SECTORS);
        if (!sec || nx < 1 || nz < 1 || nx > 256 || nz > 256) continue;
        for (int k = 0; k < nx * nz; ++k) {
            const uint16_t fdi = rd<uint16_t>(sec + static_cast<size_t>(k) * tr1::SECTOR_STRIDE, tr1::SECTOR_FD_INDEX);
            if (!fdi) continue;
            const uint16_t* p = fd + fdi;
            for (int guard = 0; guard < 8; ++guard) {
                const uint16_t e = *p++;
                const int fn_type = e & 0x1F;
                if (fn_type == 1 || fn_type == 2 || fn_type == 3) {
                    ++p;
                } else if (fn_type == 4) {
                    const int type = (e >> 8) & 0x7F;
                    ++p;   // timer, once, mask
                    int ref = -1;
                    bool end = false;
                    if (type == kTrigSwitch || type == kTrigKey || type == kTrigPickup) {
                        const uint16_t w = *p++;
                        ref = w & 0x3FF;
                        end = (w & 0x8000) != 0;
                    }
                    for (int a = 0; !end && a < 64; ++a) {
                        const uint16_t w = *p++;
                        const int act = (w >> 10) & 0x1F;
                        end = (w & 0x8000) != 0;
                        if (act == kActObject) fn(type, ref, w & 0x3FF);
                        if (act == kActCamera) end = (*p++ & 0x8000) != 0;
                    }
                } else if (fn_type != 5 && fn_type != 6) {   // (5: lava; 6, the second game's: a wall to climb)
                    break;   // not an entry: stop here
                }
                if (e & 0x8000) break;
            }
        }
    }
}

}  // namespace

void read_marks(const uint8_t* rooms, int count, const uint16_t* fd, const uint8_t* items, Level* out) {
    std::vector<Mark> next;
    std::vector<char> taken;   // items seen in the rooms' lists (index): the item array reaches at least that far
    if (rooms && items && count > 0 && count <= tr1::MAX_ROOMS_SANITY) {
        for (int i = 0; i < count; ++i) {
            int16_t idx = rd<int16_t>(rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE, tr1::ROOM_ITEM_LIST);
            for (int guard = 0; idx >= 0 && guard < 1024; ++guard) {
                const uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
                if (static_cast<size_t>(idx) >= taken.size()) taken.resize(static_cast<size_t>(idx) + 1, 0);
                if (taken[idx]) break;   // (a list running in a circle)
                taken[idx] = 1;
                Mark m;
                int sub = 0;
                m.object = rd<int16_t>(it, tr1::ITEM_OBJECT);
                m.kind = static_cast<uint8_t>(mark_kind(m.object, &sub));
                if (m.kind) {
                    m.item = idx;
                    m.sub = static_cast<uint8_t>(sub);
                    m.x = rd<int32_t>(it, tr1::ITEM_POS_X);
                    m.y = rd<int32_t>(it, tr1::ITEM_POS_Y);
                    m.z = rd<int32_t>(it, tr1::ITEM_POS_Z);
                    m.room = rd<int16_t>(it, tr1::ITEM_ROOM);
                    m.yaw = static_cast<uint16_t>(rd<int16_t>(it, tr1::ITEM_ROT_Y));
                    next.push_back(m);
                }
                idx = rd<int16_t>(it, tr1::ITEM_NEXT_ITEM);
            }
        }
        std::sort(next.begin(), next.end(), [](const Mark& a, const Mark& b) { return a.item < b.item; });
        if (fd) {
            each_trigger(rooms, count, fd, [&](int type, int ref, int target) {
                auto t = std::lower_bound(next.begin(), next.end(), target,
                                          [](const Mark& m, int v) { return m.item < v; });
                if (t == next.end() || t->item != target || (t->kind != kMarkDoor && t->kind != kMarkHatch)) return;
                int ref_object = -1;
                if (ref >= 0 && static_cast<size_t>(ref) < taken.size()) {
                    ref_object = rd<int16_t>(items + static_cast<size_t>(ref) * tr1::ITEM_STRIDE, tr1::ITEM_OBJECT);
                    // A filled puzzle slot is still the slot (a save loaded after it was filled).
                    int s = 0;
                    if (mark_kind(ref_object, &s) == kMarkPuzzle) ref_object = tr1::O_PUZZLE_HOLE1 + s;
                }
                t->lock = std::max(t->lock, lock_of(type, ref_object));
            });
        }
    }
    for (Mark& m : next)
        for (const Mark& o : out->marks)
            if (o.item == m.item && o.kind == m.kind) {
                m.found = o.found;
                m.used = o.used;
                m.found_ms = o.found_ms;
            }
    out->marks.swap(next);
}

int find_marks(Level& L, uint32_t now_ms) {
    int added = 0;
    for (Mark& m : L.marks) {
        if (m.found) continue;
        // Explored floor in the block of 3 x 3 sectors round it, not far above or below it: for a door that is either
        // side of it, for a lever or keyhole the floor in front of it (walls are a whole sector thick).
        const int cx = m.x >> 10, cz = m.z >> 10;
        bool hit = false;
        for (const Room& R : L.rooms) {
            if (R.twin || hit) continue;
            const int x0 = R.x >> 10, z0 = R.z >> 10;
            if (cx + 1 < x0 || cx - 1 >= x0 + R.nx || cz + 1 < z0 || cz - 1 >= z0 + R.nz) continue;
            for (int dx = -1; dx <= 1 && !hit; ++dx)
                for (int dz = -1; dz <= 1 && !hit; ++dz) {
                    const int xi = cx + dx - x0, zi = cz + dz - z0;
                    if (xi < 0 || xi >= R.nx || zi < 0 || zi >= R.nz) continue;
                    const int k = zi + xi * R.nz;
                    if (!R.seen[k] || R.floor[k] == kWall || R.door[k] >= 0) continue;
                    hit = std::abs(floor_y(R, k, 512, 512) - m.y) <= 6 * kClick;
                }
        }
        if (hit) {
            m.found = true;
            m.found_ms = now_ms;
            ++added;
        }
    }
    return added;
}

void clear_seen(Level& L) {
    for (Room& R : L.rooms) std::fill(R.seen.begin(), R.seen.end(), static_cast<uint8_t>(0));
    for (Mark& m : L.marks) {
        m.found = m.used = false;
        m.found_ms = 0;
    }
}

int count_seen(const Level& L) {
    int n = 0;
    for (const Room& R : L.rooms)
        for (uint8_t s : R.seen) n += s ? 1 : 0;
    return n;
}

// File: "TRRM", version 2, level number, level hash, room count (each uint32), then for every room uint16 nx, uint16
// nz and its seen bits (index k at byte k / 8, bit k % 8); then (version 2) uint32 marker count and for each marker
// uint16 item, uint16 object (as read with the level), uint8 bits (1 found, 2 used).
namespace {
constexpr uint32_t kMagic = 0x4D525254;   // "TRRM"
constexpr uint32_t kVersion = 2;
void put32(std::vector<uint8_t>& v, uint32_t x) {
    for (int b = 0; b < 4; ++b) v.push_back(static_cast<uint8_t>(x >> (8 * b)));
}
}  // namespace

std::vector<uint8_t> save_seen(const Level& L) {
    std::vector<uint8_t> v;
    put32(v, kMagic);
    put32(v, kVersion);
    put32(v, static_cast<uint32_t>(L.number));
    put32(v, L.hash);
    put32(v, static_cast<uint32_t>(L.rooms.size()));
    for (const Room& R : L.rooms) {
        v.push_back(static_cast<uint8_t>(R.nx));
        v.push_back(static_cast<uint8_t>(R.nx >> 8));
        v.push_back(static_cast<uint8_t>(R.nz));
        v.push_back(static_cast<uint8_t>(R.nz >> 8));
        const size_t base = v.size();
        v.resize(base + (static_cast<size_t>(R.sectors()) + 7) / 8, 0);
        for (int k = 0; k < R.sectors(); ++k)
            if (R.seen[k]) v[base + k / 8] |= static_cast<uint8_t>(1u << (k % 8));
    }
    put32(v, static_cast<uint32_t>(L.marks.size()));
    for (const Mark& m : L.marks) {
        v.push_back(static_cast<uint8_t>(m.item));
        v.push_back(static_cast<uint8_t>(m.item >> 8));
        v.push_back(static_cast<uint8_t>(m.object));
        v.push_back(static_cast<uint8_t>(m.object >> 8));
        v.push_back(static_cast<uint8_t>((m.found ? 1 : 0) | (m.used ? 2 : 0)));
    }
    return v;
}

bool load_seen(Level& L, const uint8_t* data, size_t n) {
    auto get32 = [&](size_t off) {
        uint32_t x = 0;
        for (int b = 0; b < 4; ++b) x |= static_cast<uint32_t>(data[off + b]) << (8 * b);
        return x;
    };
    if (!data || n < 20 || get32(0) != kMagic || get32(4) < 1 || get32(4) > kVersion) return false;
    const uint32_t version = get32(4);
    if (get32(8) != static_cast<uint32_t>(L.number) || get32(12) != L.hash || get32(16) != L.rooms.size()) return false;
    size_t off = 20;
    for (Room& R : L.rooms) {
        if (off + 4 > n) return false;
        const int nx = data[off] | (data[off + 1] << 8), nz = data[off + 2] | (data[off + 3] << 8);
        off += 4;
        const size_t bytes = (static_cast<size_t>(nx) * nz + 7) / 8;
        if (off + bytes > n) return false;
        if (nx == R.nx && nz == R.nz)
            for (int k = 0; k < R.sectors(); ++k) R.seen[k] = (data[off + k / 8] >> (k % 8)) & 1;
        off += bytes;
    }
    if (version < 2) return true;
    if (off + 4 > n) return false;
    const uint32_t marks = get32(off);
    off += 4;
    if (marks > (n - off) / 5) return false;
    for (uint32_t i = 0; i < marks; ++i, off += 5) {
        const int item = data[off] | (data[off + 1] << 8);
        const int object = static_cast<int16_t>(data[off + 2] | (data[off + 3] << 8));
        const int kind = mark_kind(object, nullptr);
        for (Mark& m : L.marks)
            if (m.item == item && m.kind == kind) {
                m.found = (data[off + 4] & 1) != 0;
                m.used = (data[off + 4] & 2) != 0;
                m.found_ms = 0;
            }
    }
    return true;
}

// ---- drawing ----

namespace {

struct Rgb { float r, g, b; };

uint32_t premul(float r, float g, float b, float a) {
    a = clampf(a, 0.f, 1.f);
    auto c = [&](float v) { return static_cast<uint32_t>(clampf(v, 0.f, 1.f) * a * 255.f + 0.5f); };
    return c(b) | (c(g) << 8) | (c(r) << 16) | (static_cast<uint32_t>(a * 255.f + 0.5f) << 24);
}

// Premultiplied src over dst.
inline void over(uint32_t& d, uint32_t s) {
    const uint32_t a = s >> 24;
    if (a == 0) return;
    if (a == 255) { d = s; return; }
    const uint32_t ia = 255 - a;
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        const uint32_t dc = (d >> sh) & 0xFF, sc = (s >> sh) & 0xFF;
        uint32_t v = sc + (dc * ia + 127) / 255;
        if (v > 255) v = 255;
        out |= v << sh;
    }
    d = out;
}

// The same onto something opaque, two channels at a time: the plan's floors are many layers of a whole screen.
inline void lay(uint32_t& d, uint32_t s) {
    const uint32_t k = 256 - ((s >> 24) + (s >> 31));
    d = 0xff000000u | (((d & 0xff00ff) * k >> 8 & 0xff00ff) + (s & 0xff00ff)) | (((d & 0xff00) * k >> 8 & 0xff00) + (s & 0xff00));
}

void fill_rect(uint32_t* pix, int w, int h, int x0, int y0, int x1, int y1, uint32_t c) {
    x0 = clampi(x0, 0, w);
    x1 = clampi(x1, 0, w);
    y0 = clampi(y0, 0, h);
    y1 = clampi(y1, 0, h);
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = pix + static_cast<size_t>(y) * w;
        for (int x = x0; x < x1; ++x) over(row[x], c);
    }
}

// How much of a sector `dist` units above or below her feet shows: her own level fully, other levels faded.
float layer_alpha(int dist) {
    if (dist <= 1280) return 1.f;
    return clampf(1.f - (dist - 1280) / 4096.f * 0.75f, 0.25f, 1.f);
}

// Brightness of a floor `up` units above her feet (negative: below): higher floors lighter, as seen from above.
float shade(int up) { return 1.f + clampf(up / 3072.f, -0.42f, 0.28f); }

const Rgb kSand = {0.78f, 0.69f, 0.52f};
const Rgb kWater = {0.33f, 0.56f, 0.70f};
const Rgb kHole = {0.12f, 0.11f, 0.10f};
const Rgb kWallCol = {0.98f, 0.93f, 0.80f};

// Point in the (possibly concave) polygon p[0..n-1], by crossings.
bool inside(const double (*p)[2], int n, double x, double y) {
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if ((p[i][1] > y) != (p[j][1] > y) &&
            x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0])
            in = !in;
    }
    return in;
}

void poly(uint32_t* pix, int w, int h, const double (*p)[2], int n, float r, float g, float b, float a) {
    double x0 = p[0][0], x1 = x0, y0 = p[0][1], y1 = y0;
    for (int i = 1; i < n; ++i) {
        x0 = std::min(x0, p[i][0]); x1 = std::max(x1, p[i][0]);
        y0 = std::min(y0, p[i][1]); y1 = std::max(y1, p[i][1]);
    }
    for (int y = std::max(0, static_cast<int>(y0) - 1); y <= std::min(h - 1, static_cast<int>(y1) + 1); ++y)
        for (int x = std::max(0, static_cast<int>(x0) - 1); x <= std::min(w - 1, static_cast<int>(x1) + 1); ++x) {
            int hit = 0;
            for (int sy = 0; sy < 4; ++sy)
                for (int sx = 0; sx < 4; ++sx) hit += inside(p, n, x + (sx + 0.5) / 4.0, y + (sy + 0.5) / 4.0);
            if (hit) over(pix[static_cast<size_t>(y) * w + x], premul(r, g, b, a * hit / 16.f));
        }
}

void glow(uint32_t* pix, int w, int h, double cx, double cy, double rad, float r, float g, float b, float a) {
    for (int y = std::max(0, static_cast<int>(cy - rad)); y <= std::min(h - 1, static_cast<int>(cy + rad)); ++y)
        for (int x = std::max(0, static_cast<int>(cx - rad)); x <= std::min(w - 1, static_cast<int>(cx + rad)); ++x) {
            const double d = std::hypot(x + 0.5 - cx, y + 0.5 - cy) / rad;
            if (d >= 1.0) continue;
            over(pix[static_cast<size_t>(y) * w + x], premul(r, g, b, static_cast<float>(a * (1.0 - d) * (1.0 - d))));
        }
}

}  // namespace

void arrow(uint32_t* pix, int w, int h, double cx, double cy, double yaw, double size, float r, float g, float b) {
    const double dx = std::sin(yaw), dy = -std::cos(yaw);   // forward, on screen
    const double px = -dy, py = dx;                          // to its right
    auto shape = [&](double s, double (*out)[2]) {
        const double pts[4][2] = {{0.60, 0.0}, {-0.42, 0.42}, {-0.16, 0.0}, {-0.42, -0.42}};
        for (int i = 0; i < 4; ++i) {
            out[i][0] = cx + (dx * pts[i][0] + px * pts[i][1]) * s;
            out[i][1] = cy + (dy * pts[i][0] + py * pts[i][1]) * s;
        }
    };
    double outline[4][2], body[4][2];
    shape(size * 1.28, outline);
    shape(size, body);
    poly(pix, w, h, outline, 4, 0.06f, 0.05f, 0.04f, 0.85f);
    poly(pix, w, h, body, 4, r, g, b, 1.f);
}

void lara_arrow(uint32_t* pix, int w, int h, double cx, double cy, double yaw, double size) {
    glow(pix, w, h, cx, cy, size * 1.25, 1.f, 0.62f, 0.18f, 0.35f);
    arrow(pix, w, h, cx, cy, yaw, size, 1.f, 0.66f, 0.20f);
}

// ---- markers ----

namespace {

const Rgb kKeyCol = {1.00f, 0.80f, 0.30f};
const Rgb kPuzzleCol = {0.80f, 0.64f, 1.00f};
const Rgb kLeverCol = {0.40f, 0.93f, 0.84f};
const Rgb kUwLeverCol = {0.50f, 0.78f, 1.00f};
const Rgb kDoneCol = {0.62f, 0.62f, 0.60f};
const Rgb kLockCol = {0.97f, 0.33f, 0.26f};
const Rgb kShutCol = {0.95f, 0.91f, 0.82f};
const Rgb kOpenCol = {0.48f, 0.86f, 0.48f};
const Rgb kInk = {0.07f, 0.06f, 0.05f};
constexpr uint32_t kPingMs = 1500;   // how long a marker just found sends out rings

// Anti-aliased shapes, by distance (premultiplied, over).
template <class Cov> void shade_box(uint32_t* pix, int w, int h, double x0, double y0, double x1, double y1, Rgb c, float a,
                                    Cov cov) {
    for (int y = std::max(0, static_cast<int>(std::floor(y0))); y <= std::min(h - 1, static_cast<int>(std::ceil(y1))); ++y)
        for (int x = std::max(0, static_cast<int>(std::floor(x0))); x <= std::min(w - 1, static_cast<int>(std::ceil(x1))); ++x) {
            const float k = cov(x + 0.5, y + 0.5);
            if (k > 0.f) over(pix[static_cast<size_t>(y) * w + x], premul(c.r, c.g, c.b, a * std::min(1.f, k)));
        }
}
void disc(uint32_t* pix, int w, int h, double cx, double cy, double r, Rgb c, float a) {
    shade_box(pix, w, h, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1, c, a, [&](double x, double y) {
        return clampf(static_cast<float>(r + 0.5 - std::hypot(x - cx, y - cy)), 0.f, 1.f);
    });
}
void ring(uint32_t* pix, int w, int h, double cx, double cy, double r, double t, Rgb c, float a) {
    shade_box(pix, w, h, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1, c, a, [&](double x, double y) {
        const double d = std::hypot(x - cx, y - cy);
        return clampf(static_cast<float>(r + 0.5 - d), 0.f, 1.f) * clampf(static_cast<float>(d - (r - t) + 0.5), 0.f, 1.f);
    });
}
// A line t pixels thick with round ends.
void seg(uint32_t* pix, int w, int h, double x0, double y0, double x1, double y1, double t, Rgb c, float a) {
    const double r = t * 0.5, vx = x1 - x0, vy = y1 - y0, len2 = std::max(1e-9, vx * vx + vy * vy);
    shade_box(pix, w, h, std::min(x0, x1) - r - 1, std::min(y0, y1) - r - 1, std::max(x0, x1) + r + 1,
              std::max(y0, y1) + r + 1, c, a, [&](double x, double y) {
                  const double u = clampf(static_cast<float>(((x - x0) * vx + (y - y0) * vy) / len2), 0.f, 1.f);
                  return clampf(static_cast<float>(r + 0.5 - std::hypot(x - (x0 + u * vx), y - (y0 + u * vy))), 0.f, 1.f);
              });
}
void shape(uint32_t* pix, int w, int h, double cx, double cy, double s, const double (*pts)[2], int n, Rgb c, float a) {
    double p[8][2];
    for (int i = 0; i < n && i < 8; ++i) {
        p[i][0] = cx + pts[i][0] * s;
        p[i][1] = cy + pts[i][1] * s;
    }
    poly(pix, w, h, p, n, c.r, c.g, c.b, a);
}

Rgb kind_colour(const Mark& m) {
    switch (m.kind) {
        case kMarkKeyhole: return kKeyCol;
        case kMarkPuzzle: return kPuzzleCol;
        case kMarkLever: return m.sub ? kUwLeverCol : kLeverCol;
        default: return kShutCol;
    }
}

// The glyphs, s = the badge radius.
void glyph_keyhole(uint32_t* pix, int w, int h, double cx, double cy, double s, Rgb c, float a) {
    disc(pix, w, h, cx, cy - 0.20 * s, 0.25 * s, c, a);
    const double body[4][2] = {{-0.11, -0.10}, {0.11, -0.10}, {0.21, 0.46}, {-0.21, 0.46}};
    shape(pix, w, h, cx, cy, s, body, 4, c, a);
}
void glyph_gem(uint32_t* pix, int w, int h, double cx, double cy, double s, Rgb c, float a) {
    const double outer[4][2] = {{0.0, -0.52}, {0.44, 0.0}, {0.0, 0.52}, {-0.44, 0.0}};
    const double inner[4][2] = {{0.0, -0.20}, {0.17, 0.0}, {0.0, 0.20}, {-0.17, 0.0}};
    shape(pix, w, h, cx, cy, s, outer, 4, c, a);
    shape(pix, w, h, cx, cy, s, inner, 4, kInk, a * 0.75f);
}
void glyph_lever(uint32_t* pix, int w, int h, double cx, double cy, double s, Rgb c, float a, bool moved) {
    const double t = std::max(1.4, 0.15 * s);
    seg(pix, w, h, cx - 0.40 * s, cy + 0.40 * s, cx + 0.40 * s, cy + 0.40 * s, t * 1.15, c, a);
    const double ex = cx + (moved ? 0.34 : -0.34) * s, ey = cy - 0.36 * s;
    seg(pix, w, h, cx, cy + 0.36 * s, ex, ey, t, c, a);
    disc(pix, w, h, ex, ey, std::max(1.5, 0.17 * s), c, a);
}
void glyph_padlock(uint32_t* pix, int w, int h, double cx, double cy, double s, Rgb c, float a) {
    ring(pix, w, h, cx, cy - 0.10 * s, 0.26 * s, std::max(1.2, 0.11 * s), c, a);
    const double body[4][2] = {{-0.34, -0.02}, {0.34, -0.02}, {0.34, 0.44}, {-0.34, 0.44}};
    shape(pix, w, h, cx, cy, s, body, 4, c, a);
}

// A round badge (dark disc, coloured rim) for keyholes, slots, levers and the lock on a door.
void badge(uint32_t* pix, int w, int h, double cx, double cy, double s, Rgb rim, float a) {
    disc(pix, w, h, cx, cy, s + 1.2, kInk, 0.88f * a);
    ring(pix, w, h, cx, cy, s, std::max(1.3, s * 0.15), rim, a);
}

void lock_glyph(uint32_t* pix, int w, int h, double cx, double cy, double s, uint8_t lock, float a) {
    switch (lock) {
        case kLockKey: glyph_keyhole(pix, w, h, cx, cy, s, kKeyCol, a); break;
        case kLockPuzzle: glyph_gem(pix, w, h, cx, cy, s, kPuzzleCol, a); break;
        case kLockLever: glyph_lever(pix, w, h, cx, cy, s, kLeverCol, a, false); break;
        default: glyph_padlock(pix, w, h, cx, cy, s, kLockCol, a); break;
    }
}

}  // namespace

void mark_icon(uint32_t* pix, int w, int h, double cx, double cy, double s, const Mark& m, float alpha) {
    const bool spent = m.kind == kMarkLever ? m.used : m.done;
    const Rgb c = spent ? kDoneCol : kind_colour(m);
    if (m.kind == kMarkDoor || m.kind == kMarkHatch) {
        // A door seen on its own (the key): a short bar, and the lock's badge on it when it is locked.
        const Rgb bc = m.done ? kOpenCol : (mark_locked(m) ? kLockCol : kShutCol);
        seg(pix, w, h, cx - s * 1.1, cy, cx + s * 1.1, cy, std::max(4.0, s * 0.62), kInk, 0.85f * alpha);
        seg(pix, w, h, cx - s * 1.1, cy, cx + s * 1.1, cy, std::max(2.5, s * 0.40), bc, (m.done ? 0.7f : 1.f) * alpha);
        if (mark_locked(m) && m.lock != kLockOther) {
            badge(pix, w, h, cx, cy, s * 0.72, kLockCol, alpha);
            lock_glyph(pix, w, h, cx, cy, s * 0.72, m.lock, alpha);
        }
        return;
    }
    // Ready (she has what fits, a lever not pulled yet): a halo and a second rim. Waiting for a key or piece she has
    // not found: a dimmer rim and glyph.
    if (mark_urgent(m)) {
        glow(pix, w, h, cx, cy, s * 2.7, c.r, c.g, c.b, 0.9f * alpha);
        ring(pix, w, h, cx, cy, s * 1.45, std::max(1.2, s * 0.13), c, 0.95f * alpha);
    }
    const bool waiting = (m.kind == kMarkKeyhole || m.kind == kMarkPuzzle) && !m.have && !m.done;
    const float ga = waiting ? 0.55f : 1.f;
    const Rgb rim = waiting ? Rgb{c.r * 0.62f, c.g * 0.62f, c.b * 0.62f} : c;
    badge(pix, w, h, cx, cy, s, rim, (spent ? 0.75f : 1.f) * alpha);
    switch (m.kind) {
        case kMarkKeyhole: glyph_keyhole(pix, w, h, cx, cy, s, c, ga * alpha); break;
        case kMarkPuzzle: glyph_gem(pix, w, h, cx, cy, s, c, ga * alpha); break;
        case kMarkLever: glyph_lever(pix, w, h, cx, cy, s, c, alpha, m.done); break;
        default: break;
    }
}

bool marks_pinging(const Level& L, uint32_t now_ms) {
    for (const Mark& m : L.marks)
        if (m.found_ms && mark_shown(m) && now_ms - m.found_ms < kPingMs) return true;
    return false;
}

void paint_marks(const Level& L, const MarkView& v, uint32_t* pix, int w, int h) {
    const double cs = std::cos(v.rot), sn = std::sin(v.rot);
    // World offset -> picture offset (north-up offset (ux, uy), then turned as minimap() turns the picture).
    auto to_screen = [&](double dx, double dz, double* sx, double* sy) {
        const double ux = dx * v.ppu, uy = -dz * v.ppu;
        *sx = ux * cs + uy * sn;
        *sy = -ux * sn + uy * cs;
    };
    const double s = v.icon;
    const double S = kSector * v.ppu;
    struct Pip { double d, ang; const Mark* m; };
    std::vector<Pip> pips;
    // Doors and hatches first (under the badges), then the rest; urgent ones last.
    for (int pass = 0; pass < 3; ++pass)
        for (const Mark& m : L.marks) {
            if (!mark_shown(m)) continue;
            const bool door = m.kind == kMarkDoor || m.kind == kMarkHatch;
            if ((pass == 0) != door || (pass == 2) != (!door && mark_urgent(m))) continue;
            double ox, oy;
            to_screen(m.x - v.cx, m.z - v.cz, &ox, &oy);
            const double px = v.ox + ox, py = v.oy + oy, dist = std::hypot(ox, oy);
            if (v.clip > 0.0 && dist > v.clip - s * 0.7) {
                if (mark_urgent(m)) pips.push_back({dist, std::atan2(ox, -oy), &m});
                continue;
            }
            if (v.clip <= 0.0 && (px < -4 * s || py < -4 * s || px > w + 4 * s || py > h + 4 * s)) continue;
            const float la = std::max(0.45f, layer_alpha(std::abs(m.y - v.lara_y)));
            if (door) {
                // A bar across the doorway (along the door's face), a square for a hatch in the floor or ceiling.
                const Rgb bc = m.done ? kOpenCol : (mark_locked(m) ? kLockCol : kShutCol);
                const double th = m.yaw * (2.0 * kPi / 65536.0);
                const double half = std::max(s * 1.1, S * 0.46);
                const double t = clampf(static_cast<float>(S * 0.16), 3.f, static_cast<float>(s * 0.75));
                if (m.kind == kMarkDoor) {
                    double ax, ay;
                    to_screen(std::cos(th), -std::sin(th), &ax, &ay);   // along the door's face, 1 unit
                    const double l = std::max(1e-6, std::hypot(ax, ay));
                    ax /= l;
                    ay /= l;
                    const double x0 = px - ax * half, y0 = py - ay * half, x1 = px + ax * half, y1 = py + ay * half;
                    if (m.done) {
                        seg(pix, w, h, x0, y0, x1, y1, t * 0.55 + 2.0, kInk, 0.45f * la);
                        seg(pix, w, h, x0, y0, x1, y1, t * 0.55, bc, 0.75f * la);
                    } else {
                        seg(pix, w, h, x0, y0, x1, y1, t + 2.4, kInk, 0.9f * la);
                        seg(pix, w, h, x0, y0, x1, y1, t, bc, la);
                    }
                } else {
                    double c4[4][2];
                    const double k[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
                    for (int i = 0; i < 4; ++i) {
                        double qx, qy;
                        to_screen(k[i][0] * half * 0.8 / v.ppu, k[i][1] * half * 0.8 / v.ppu, &qx, &qy);
                        c4[i][0] = px + qx;
                        c4[i][1] = py + qy;
                    }
                    for (int i = 0; i < 4; ++i) {
                        const int j = (i + 1) % 4;
                        seg(pix, w, h, c4[i][0], c4[i][1], c4[j][0], c4[j][1], (m.done ? t * 0.5 : t) + 2.0, kInk,
                            (m.done ? 0.45f : 0.85f) * la);
                    }
                    for (int i = 0; i < 4; ++i) {
                        const int j = (i + 1) % 4;
                        seg(pix, w, h, c4[i][0], c4[i][1], c4[j][0], c4[j][1], m.done ? t * 0.5 : t, bc,
                            (m.done ? 0.75f : 1.f) * la);
                    }
                }
                if (mark_locked(m) && m.lock != kLockOther) {
                    badge(pix, w, h, px, py, s * 0.78, kLockCol, la);
                    lock_glyph(pix, w, h, px, py, s * 0.78, m.lock, la);
                }
            } else {
                mark_icon(pix, w, h, px, py, s, m, la);
            }
            // Just found: two rings going out from it.
            if (m.found_ms && v.now_ms - m.found_ms < kPingMs) {
                const Rgb c = door ? (mark_locked(m) ? kLockCol : kShutCol) : kind_colour(m);
                for (int r = 0; r < 2; ++r) {
                    const double f = (static_cast<double>(v.now_ms - m.found_ms) - r * 350.0) / (kPingMs - 350.0);
                    if (f < 0.0 || f > 1.0) continue;
                    ring(pix, w, h, px, py, s * (1.2 + 2.8 * f), std::max(1.5, s * 0.22 * (1.0 - f) + 1.0), c,
                         static_cast<float>(0.9 * (1.0 - f)));
                }
            }
        }
    // Urgent ones beyond the minimap's edge: a small pointer on the rim toward each (the nearest few).
    std::sort(pips.begin(), pips.end(), [](const Pip& a, const Pip& b) { return a.d < b.d; });
    for (size_t i = 0; i < pips.size() && i < 6; ++i) {
        const Rgb c = kind_colour(*pips[i].m);
        const double ang = pips[i].ang, r = v.clip - s * 0.55;
        const double fx = std::sin(ang), fy = -std::cos(ang);   // outward
        const double px = v.ox + fx * r, py = v.oy + fy * r;
        const double tip[3][2] = {{fx * 0.75, fy * 0.75}, {-fy * 0.55 - fx * 0.35, fx * 0.55 - fy * 0.35},
                                  {fy * 0.55 - fx * 0.35, -fx * 0.55 - fy * 0.35}};
        const double outline[3][2] = {{tip[0][0] * 1.35, tip[0][1] * 1.35}, {tip[1][0] * 1.35, tip[1][1] * 1.35},
                                      {tip[2][0] * 1.35, tip[2][1] * 1.35}};
        shape(pix, w, h, px, py, s, outline, 3, kInk, 0.85f);
        shape(pix, w, h, px, py, s, tip, 3, c, 1.f);
    }
}

// On the town plan the floors have its colours.
static Rgb sheet_floor(bool night, bool hole, bool water, bool open) {
    if (hole) return night ? Rgb{.09f, .10f, .11f} : Rgb{.62f, .57f, .50f};
    if (water) return night ? Rgb{.13f, .22f, .30f} : Rgb{.68f, .80f, .85f};
    if (open) return night ? Rgb{.19f, .27f, .21f} : Rgb{.76f, .84f, .66f};
    return night ? Rgb{.33f, .30f, .28f} : Rgb{.95f, .90f, .80f};
}

void paint(const Level& L, const View& v, uint32_t* pix) {
    const int w = v.w, h = v.h;
    if (w <= 0 || h <= 0) return;
    const uint32_t bg = premul(0.030f, 0.035f, 0.050f, v.bg_alpha);
    const bool home = L.number == 0;
    if (!v.sheet) std::fill_n(pix,size_t(w)*h,home ? 0xff101b25u : bg);
    if (home && !v.sheet) {
        draw_plan(L.plan, v, pix);
        if (v.overview) return;
    }

    // Every explored floor, the farthest from her height first, so her own level ends up on top.
    struct Cell { int dist; int room; int idx; int fy; };
    std::vector<Cell> cells;
    const int ref = v.lara ? v.lara_y : 0;
    for (int r = 0; r < static_cast<int>(L.rooms.size()); ++r) {
        const Room& R = L.rooms[r];
        if (R.twin) continue;
        // Only the manor needs the height-sorted floor plan over the street map.
        // Reject whole off-screen rooms before touching their sectors.
        if (home && L.plan.town && !manor_room(R) && (!v.sheet || R.open || R.water)) continue;
        if (v.sheet && R.open && R.x < 26 * kSector) continue;
        if ((R.x-v.cx)*v.ppu > w*.5 || (R.x-v.cx+R.nx*kSector)*v.ppu < -w*.5 ||
            (R.z-v.cz)*v.ppu > h*.5 || (R.z-v.cz+R.nz*kSector)*v.ppu < -h*.5) continue;
        for (int k = 0; k < R.sectors(); ++k) {
            if ((!home && !R.seen[k]) || R.floor[k] == kWall || R.door[k] >= 0) continue;
            const int fy = floor_y(R, k, 512, 512);
            if (v.sheet && std::abs(fy - ref) > 4600) continue;     // the plan has the house from outside: no ghosts of far storeys
            cells.push_back({std::abs(fy - ref), r, k, fy});
        }
    }
    std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) {
        if (a.dist != b.dist) return a.dist > b.dist;
        return a.room != b.room ? a.room < b.room : a.idx < b.idx;
    });

    const double S = kSector * v.ppu;   // pixels a sector
    const int tw = std::max(2, static_cast<int>(std::lround(S * 0.10)));   // wall line
    const int tl = std::max(1, static_cast<int>(std::lround(S * 0.05)));   // ledge line
    const bool grid = !home && S >= 12.0;
    // On the plan heights only tint the floors: it has its own light.
    const auto lit = [&](int up) { const float k = shade(up); return v.sheet ? 1.f + (k - 1.f) * .4f : k; };
    for (const Cell& c : cells) {
        const Room& R = L.rooms[c.room];
        const int xi = c.idx / R.nz, zi = c.idx % R.nz;
        const double wx = R.x + static_cast<double>(xi) * kSector, wz = R.z + static_cast<double>(zi) * kSector;
        const double sx0 = (wx - v.cx) * v.ppu + w * 0.5, sy1 = h * 0.5 - (wz - v.cz) * v.ppu;
        // The far edges by the neighbour's own sum: `sx0 + S` may round the other way and leave a gap of a pixel, a line
        // across the floor like a wall that is not there.
        const double sx1 = (wx + kSector - v.cx) * v.ppu + w * 0.5, sy0 = h * 0.5 - (wz + kSector - v.cz) * v.ppu;
        const int X0 = static_cast<int>(std::floor(sx0 + 0.5)), X1 = static_cast<int>(std::floor(sx1 + 0.5));
        const int Y0 = static_cast<int>(std::floor(sy0 + 0.5)), Y1 = static_cast<int>(std::floor(sy1 + 0.5));
        if (X1 <= v.left || X0 >= w || Y1 <= 0 || Y0 >= h || X1 <= X0 || Y1 <= Y0) continue;
        const float la = layer_alpha(c.dist);
        const bool hole = R.pit[c.idx] != kNoRoom;
        const Rgb base = v.sheet ? sheet_floor(v.sheet == 2, hole, R.water, R.open) : hole ? kHole : (R.water ? kWater : home ? Rgb{.35f,.45f,.50f} : kSand);
        const float fa = la * (hole ? 0.55f : v.sheet ? 1.f : 0.96f);
        const bool sloped = (R.tilt_x[c.idx] || R.tilt_z[c.idx]) && S >= 6.0 && !hole;
        const int ys = std::max(0, Y0), ye = std::min(h, Y1), xs = std::max(0, X0), xe = std::min(w, X1);
        if (!sloped) {
            const float k = hole ? 1.f : lit(ref - c.fy);
            const uint32_t col = premul(base.r * k, base.g * k, base.b * k, fa);
            const uint32_t line = premul(base.r * k * 0.82f, base.g * k * 0.82f, base.b * k * 0.82f, fa);
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pix + static_cast<size_t>(y) * w;
                if (v.sheet) {
                    const int a = std::max(xs, v.left);
                    if ((col >> 24) == 255) std::fill(row + a, row + std::max(a, xe), col);
                    else for (int x = a; x < xe; ++x) lay(row[x], col);
                    continue;
                }
                for (int x = xs; x < xe; ++x) over(row[x], grid && (x == X0 || y == Y0) ? line : col);
            }
        } else if (v.sheet) {
            // A slope is a plane: its light goes evenly from corner to corner, and sixty-four steps of it are enough.
            const auto at = [&](int fx, int fz) { return static_cast<double>(floor_y(R, c.idx, fx, fz)); };
            const double f0 = at(0, 0), fxs = (at(1023, 0) - f0) / S, fzs = (at(0, 1023) - f0) / S;
            const double lo = std::min({f0, at(1023, 0), at(0, 1023), at(1023, 1023)}), hi = std::max({f0, at(1023, 0), at(0, 1023), at(1023, 1023)});
            uint32_t steps[64];
            for (int i = 0; i < 64; ++i) {
                const float k = lit(ref - static_cast<int>(lo + (hi - lo) * i / 63));
                steps[i] = premul(base.r * k, base.g * k, base.b * k, fa);
            }
            const double per = 63 / std::max(1., hi - lo);
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pix + static_cast<size_t>(y) * w;
                const int a = std::max(xs, v.left);
                double at_ = (f0 + (sy1 - (y + 0.5)) * fzs + (a + 0.5 - sx0) * fxs - lo) * per + .5;
                for (int x = a; x < xe; ++x, at_ += fxs * per) lay(row[x], steps[clampi(static_cast<int>(at_), 0, 63)]);
            }
        } else {
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pix + static_cast<size_t>(y) * w;
                const int fz = clampi(static_cast<int>((sy1 - (y + 0.5)) / S * kSector), 0, 1023);
                for (int x = xs; x < xe; ++x) {
                    const int fx = clampi(static_cast<int>((x + 0.5 - sx0) / S * kSector), 0, 1023);
                    float k = lit(ref - floor_y(R, c.idx, fx, fz));
                    if (grid && (x == X0 || y == Y0)) k *= 0.82f;
                    over(row[x], premul(base.r * k, base.g * k, base.b * k, fa));
                }
            }
        }
        // Edges: a wall (no opening through it) gets a bright line, a drop of two clicks or more a dark one on the
        // higher side.
        const Rgb line_ = v.sheet == 1 ? Rgb{.36f, .27f, .22f} : v.sheet ? Rgb{.86f, .80f, .70f} : kWallCol;
        const uint32_t wall = premul(line_.r, line_.g, line_.b, 0.95f * la);
        const uint32_t ledge = premul(0.08f, 0.07f, 0.05f, 0.55f * la);
        struct Side { int dx, dz; };
        const Side sides[4] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};   // west, east, north (up), south (down)
        for (int s = 0; s < 4; ++s) {
            const int nxi = xi + sides[s].dx, nzi = zi + sides[s].dz;
            int kind = 0;   // 0 nothing, 1 wall, 2 ledge
            int t = tw;
            if (nxi < 0 || nxi >= R.nx || nzi < 0 || nzi >= R.nz) {
                kind = 1;
            } else {
                const int nb = nzi + nxi * R.nz;
                if (R.door[nb] >= 0) kind = 0;
                else if (R.floor[nb] == kWall) kind = 1;
                else if (!hole && R.pit[nb] == kNoRoom && (R.floor[nb] - R.floor[c.idx]) * kClick >= 2 * kClick) {
                    kind = 2;
                    t = tl;
                }
            }
            if (!kind) continue;
            const uint32_t col = kind == 1 ? wall : ledge;
            if (s == 0) fill_rect(pix, w, h, X0, Y0, X0 + t, Y1, col);
            else if (s == 1) fill_rect(pix, w, h, X1 - t, Y0, X1, Y1, col);
            else if (s == 2) fill_rect(pix, w, h, X0, Y0, X1, Y0 + t, col);
            else fill_rect(pix, w, h, X0, Y1 - t, X1, Y1, col);
        }
    }

    if (v.marks) {
        MarkView mv;
        mv.cx = v.cx;
        mv.cz = v.cz;
        mv.ox = w * 0.5;
        mv.oy = h * 0.5;
        mv.ppu = v.ppu;
        mv.lara_y = ref;
        mv.icon = clampf(static_cast<float>(S * 0.30), 7.f, 13.f);
        mv.now_ms = v.now_ms;
        paint_marks(L, mv, pix, w, h);
    }

    if (v.lara && v.marker) {
        const double lx = (v.lara_x - v.cx) * v.ppu + w * 0.5, ly = h * 0.5 - (v.lara_z - v.cz) * v.ppu;
        const double size = std::min(26.0, std::max(11.0, S * 0.62));
        glow(pix, w, h, lx, ly, size * 1.25, 1.f, 0.62f, 0.18f, 0.35f);
        arrow(pix, w, h, lx, ly, v.lara_yaw * (2.0 * kPi / 65536.0), size, 1.f, 0.66f, 0.20f);
    }
}

void minimap_north(double rot, int size, double* dx, double* dy) {
    const double r = size * 0.5 - 3.0 - size * 0.075;
    *dx = r * std::sin(-rot);
    *dy = -r * std::cos(-rot);
}

void minimap(const uint32_t* src, int d, double rot, double yaw, int size, uint32_t* out) {
    const double c = size * 0.5, R = c - 3.0, inner = R - 2.5, sc = d * 0.5;
    const double cs = std::cos(rot), sn = std::sin(rot);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const double dx = x + 0.5 - c, dy = y + 0.5 - c;
            const double r = std::sqrt(dx * dx + dy * dy);
            uint32_t p = 0;
            const float cin = clampf(static_cast<float>(inner + 0.5 - r), 0.f, 1.f);
            if (cin > 0.f) {
                // Up on the minimap is the direction `rot`: back into the north-up picture (pixel centres at +0.5).
                const double bx = sc + dx * cs - dy * sn - 0.5, by = sc + dy * cs + dx * sn - 0.5;
                const int x0 = static_cast<int>(std::floor(bx)), y0 = static_cast<int>(std::floor(by));
                const double fx = bx - x0, fy = by - y0;
                double acc[4] = {0, 0, 0, 0};
                for (int j = 0; j < 2; ++j)
                    for (int i = 0; i < 2; ++i) {
                        const int sx = clampi(x0 + i, 0, d - 1), sy = clampi(y0 + j, 0, d - 1);
                        const double wgt = (i ? fx : 1.0 - fx) * (j ? fy : 1.0 - fy);
                        const uint32_t s = src[static_cast<size_t>(sy) * d + sx];
                        for (int ch = 0; ch < 4; ++ch) acc[ch] += wgt * ((s >> (8 * ch)) & 0xFF);
                    }
                for (int ch = 0; ch < 4; ++ch)
                    p |= static_cast<uint32_t>(std::min(255.0, acc[ch] * cin + 0.5)) << (8 * ch);
            }
            // A soft dark edge outside the rim, then the rim.
            const float shadow = clampf(static_cast<float>(c - 0.5 - r), 0.f, 1.f) * clampf(static_cast<float>(r - R + 0.5), 0.f, 1.f);
            if (shadow > 0.f) over(p, premul(0.f, 0.f, 0.f, 0.45f * shadow));
            const float ring = clampf(static_cast<float>(R + 0.5 - r), 0.f, 1.f) * clampf(static_cast<float>(r - inner + 0.5), 0.f, 1.f);
            if (ring > 0.f) over(p, premul(0.90f, 0.83f, 0.66f, 0.92f * ring));
            out[static_cast<size_t>(y) * size + x] = p;
        }
    double nx, ny;
    minimap_north(rot, size, &nx, &ny);
    glow(out, size, size, c + nx, c + ny, size * 0.085, 0.f, 0.f, 0.f, 0.85f);
    const double a = std::min(20.0, std::max(9.0, size * 0.075));
    glow(out, size, size, c, c, a * 1.3, 1.f, 0.62f, 0.18f, 0.35f);
    arrow(out, size, size, c, c, yaw - rot, a, 1.f, 0.66f, 0.20f);
}

}  // namespace trmap
