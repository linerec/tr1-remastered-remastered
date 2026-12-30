// What the motorbike's riding model (bike_sim.h) sees of the running level: floors and ceilings through the game's own
// GetFloor / GetHeight / GetCeiling, the solid boxes of the static meshes, and the people of the quests. Game thread.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

#include "bike_sim.h"
#include "world_contacts.h"
#include "home_yard.h" // JOY ground
#include "common.h"
#include "game_tr1.h"
#include "street_traffic.h"

namespace trmod {

constexpr uint32_t RVA_STATIC_INFO = 0x4204E0;   // D: stride 0x1C: int16 mesh, flags (1 = no collision), 6 visible, 6 solid
constexpr uint32_t STATIC_STRIDE = 0x1C;
constexpr uint32_t ROOM_STATICS = 0x20, ROOM_STATIC_COUNT = 0x48, ROOM_STATIC_STRIDE = 20;

// Made for one tick: it gathers the static meshes round the bike, and puts back the two globals GetHeight writes.
class GameWorld : public bike::World {
public:
    GameWorld(int16_t room, float x, float y, float z, int verticalSpace=760) : room_(room), clearance_(verticalSpace) {
        saved_type_ = global<int32_t>(tr1::RVA_HEIGHT_TYPE);
        saved_trigger_ = global<uint16_t*>(tr1::RVA_TRIGGER_INDEX);
        statics(x, y, z);
    }
    ~GameWorld() override {
        global<int32_t>(tr1::RVA_HEIGHT_TYPE) = saved_type_;
        global<uint16_t*>(tr1::RVA_TRIGGER_INDEX) = saved_trigger_;
    }
    GameWorld(const GameWorld&) = delete;
    GameWorld& operator=(const GameWorld&) = delete;

    static void* sector(int x, int y, int z, int16_t* room) {
        return reinterpret_cast<void*(__fastcall*)(int, int, int, int16_t*)>(g_base + tr1::RVA_GET_FLOOR)(x, y, z, room);
    }
    static int height(void* f, int x, int y, int z) { return call(tr1::RVA_GET_HEIGHT, f, x, y, z); }

    bike::Ground at(float fx, float fy, float fz) override {
        bike::Ground g;
        const int x = static_cast<int>(std::floor(fx)), z = static_cast<int>(std::floor(fz));
        const int y = static_cast<int>(fy) - 400;
        int16_t r = room_;
        void* f = sector(x, y, z, &r);
        const int h = height(f, x, y, z);
        g.steep = global<int32_t>(tr1::RVA_HEIGHT_TYPE) == 2;
        if (h == tr1::NO_HEIGHT) {
            g.wall = true;
            g.floor = fy;
            return g;
        }
        g.floor = static_cast<float>(h);
        const int c = call(tr1::RVA_GET_CEILING, f, x, y, z);
        if (c != tr1::NO_HEIGHT && h - c < clearance_) {
            g.wall = true;
            return g;
        }
        sector(x, h - 8, z, &r);
        g.wall = (field<uint16_t>(tr1::rooms() + r * tr1::ROOM_SIZE, tr1::ROOM_FLAGS) & 1) != 0;   // water
        return g;
    }

    int vehicleItem=-1, contactedCar=0;
    bool motion=false, ignoreFleet=false;
    bool solid(float x, float y, float z, float* dx, float* dz) override {
        constexpr float kGap = 45;
        for (const Box& b : boxes_) {
            if (b.y1 < y - 620 || b.y0 > y - 70) continue;
            const float l = x - (b.x0 - kGap), r = (b.x1 + kGap) - x, n = z - (b.z0 - kGap), f = (b.z1 + kGap) - z;
            if (l <= 0 || r <= 0 || n <= 0 || f <= 0) continue;
            const float m = std::fmin(std::fmin(l, r), std::fmin(n, f));
            *dx = m == l ? -l : m == r ? r : 0;
            *dz = *dx != 0 ? 0 : m == n ? -n : f;
            return true;
        }
        double px = 0, pz = 0;
        if (!(room_ == yard::room && yard::get().sides.push(room_,int(y),x,z,int(kGap),px,pz)) && // JOY ground
            !yard::get().rails.push(room_,int(y),x,z,int(kGap),px,pz) && // JOY home
            !contacts::field().push(room_,int(y),x,z,int(kGap),px,pz) &&
            !quest_npc_push(x, y, z, street::probeRadius, &px, &pz, vehicleItem, motion, &contactedCar, ignoreFleet)) return false;
        *dx = static_cast<float>(px);
        *dz = static_cast<float>(pz);
        return true;
    }

private:
    struct Box { float x0, x1, y0, y1, z0, z1; };

    template <class T> static T& field(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }
    template <class T> static T& global(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
    static int call(uint32_t rva, void* f, int x, int y, int z) {
        return reinterpret_cast<int(__fastcall*)(void*, int, int, int)>(g_base + rva)(f, x, y, z);
    }

    // the solid boxes of the static meshes (trees, lamps, statues) in the rooms round (x, z)
    void statics(float x, float y, float z) {
        int16_t seen[16];
        int n = 0;
        for (int i = -2; i <= 2; ++i)
            for (int k = -2; k <= 2; ++k) {
                int16_t r = room_;
                sector(static_cast<int>(x) + i * 400, static_cast<int>(y) - 400, static_cast<int>(z) + k * 400, &r);
                bool have = false;
                for (int j = 0; j < n; ++j) have = have || seen[j] == r;
                if (have || n == 16) continue;
                seen[n++] = r;
                room_statics(tr1::rooms() + r * tr1::ROOM_SIZE, x, z);
            }
    }
    void room_statics(uint8_t* room, float x, float z) {
        uint8_t* s = field<uint8_t*>(room, ROOM_STATICS);
        const int count = field<int16_t>(room, ROOM_STATIC_COUNT);
        for (int j = 0; s && j < count; ++j, s += ROOM_STATIC_STRIDE) {
            const float sx = static_cast<float>(field<int32_t>(s, 0)), sy = static_cast<float>(field<int32_t>(s, 4));
            const float sz = static_cast<float>(field<int32_t>(s, 8));
            if (std::fabs(sx - x) > 2600 || std::fabs(sz - z) > 2600) continue;
            uint8_t* info = g_base + RVA_STATIC_INFO + field<int16_t>(s, 0x12) * STATIC_STRIDE;
            if (field<uint16_t>(info, 2) & 1) continue;
            const int16_t* b = &field<int16_t>(info, 0x10);   // min x, max x, min y, max y, min z, max z
            if (b[0] == b[1] || b[4] == b[5]) continue;
            float x0 = b[0], x1 = b[1], z0 = b[4], z1 = b[5];
            const int16_t rot = field<int16_t>(s, 0x0C);      // quarter turns, as 0x7220 takes them
            const float a0 = x0, a1 = x1, c0 = z0, c1 = z1;
            if (rot == -0x8000) { x0 = -a1; x1 = -a0; z0 = -c1; z1 = -c0; }
            else if (rot == -0x4000) { x0 = -c1; x1 = -c0; z0 = a0; z1 = a1; }
            else if (rot == 0x4000) { x0 = c0; x1 = c1; z0 = -a1; z1 = -a0; }
            boxes_.push_back({sx + x0, sx + x1, sy + b[2], sy + b[3], sz + z0, sz + z1});
        }
    }

    int16_t room_;
    int clearance_;
    int32_t saved_type_;
    uint16_t* saved_trigger_;
    std::vector<Box> boxes_;
};

}  // namespace trmod
