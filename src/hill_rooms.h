// JOY grid. A room owns its old sectors. Keep both borrowed arrays alive
// across loads, and never follow a pointer saved from the previous level.
#pragma once
#include "game_tr1.h"
#include <vector>
#include <cstring>

namespace trmod::city {
struct HillRooms {
    static constexpr int old=514, edge=1026, stride=tr1::SECTOR_STRIDE, side=24;
    static constexpr uint32_t CUBES=0x88;       // uint8_t* of a room: the light on whoever stands there, six sides of four bytes a sector
    struct Layer {
        std::vector<uint8_t> data, light;
        uint8_t *original=nullptr, *lit=nullptr;
        uint8_t* at(int i,int j) { return data.data()+(i*edge+j)*stride; }
        bool has(const void* p) const {
            return uintptr_t(p)-uintptr_t(data.data())<data.size();
        }
    } air, sea;
    template<class T> static T& field(uint8_t* r,int offset) { return *reinterpret_cast<T*>(r+offset); }
    static uint8_t*& first(uint8_t* r) { return field<uint8_t*>(r,tr1::ROOM_SECTORS); }
    static bool valid(uint8_t* r) {
        return first(r) && field<int16_t>(r,tr1::ROOM_NX)==old && field<int16_t>(r,tr1::ROOM_NZ)==old &&
            field<int32_t>(r,tr1::ROOM_X)==-181*1024 && field<int32_t>(r,tr1::ROOM_Z)==487*1024;
    }
    static void put(uint8_t* r,uint8_t* grid,uint8_t* cubes,int16_t sides) {
        first(r)=grid;
        field<uint8_t*>(r,CUBES)=cubes;
        field<int16_t>(r,tr1::ROOM_NX)=field<int16_t>(r,tr1::ROOM_NZ)=sides;
    }
    // The light of the open country: the cube most sectors of the room share.
    static const uint8_t* open_air(const uint8_t* cubes) {
        const uint8_t* best=cubes;
        int votes=0;
        for (size_t i=0;i<size_t(old)*old;i+=7) {
            const auto* c=cubes+i*side;
            if (!votes) best=c,votes=1;
            else votes+=memcmp(best,c,side) ? -1 : 1;
        }
        return best;
    }
    static bool extra(int x,int z) {
        const unsigned u=unsigned(x)+180u*1024, v=unsigned(z)-488u*1024;
        return u<1024*1024 && v<1024*1024 && (u>=512*1024 || v>=512*1024);
    }
    static int height(int y) { return y==tr1::NO_HEIGHT ? y-1 : y; }
    bool active(uint8_t* rooms) const {
        return rooms && !air.data.empty() && first(rooms+253*tr1::ROOM_STRIDE)==air.data.data()
            && first(rooms+179*tr1::ROOM_STRIDE)==sea.data.data();
    }
    bool open(uint8_t* rooms,const uint8_t* surf) {
        if (!rooms || !surf) return false;
        if (active(rooms)) return true;
        auto* a=rooms+253*tr1::ROOM_STRIDE;
        auto* b=rooms+179*tr1::ROOM_STRIDE;
        if (!valid(a) || !valid(b) || !field<uint8_t*>(a,CUBES) || !field<uint8_t*>(b,CUBES) || (a[tr1::ROOM_FLAGS]&1) || !(b[tr1::ROOM_FLAGS]&1)) return false;
        const auto copy=[](Layer& layer,uint8_t* r) {
            layer.original=first(r);
            layer.data.resize(edge*edge*stride);
            // Include south doors and west border. Move north and east walls.
            for (int i=0;i<edge;++i) {
                auto* line=layer.at(i,0);
                if (i<old-1) memcpy(line,first(r)+i*old*stride,(old-1)*stride);
                for (int j=i<old-1?old-1:0;j<edge;++j)
                    memcpy(line+j*stride,first(r)+(old-1)*stride,stride);
            }
            // The engine lights her by the number of her sector: without cubes of its own the hill took whatever lay behind them.
            layer.lit=field<uint8_t*>(r,CUBES);
            layer.light.resize(size_t(edge)*edge*side);
            const auto* day=open_air(layer.lit);
            for (int i=0;i<edge;++i) {
                auto* line=layer.light.data()+size_t(i)*edge*side;
                const int kept=i<old-1 ? old-1 : 0;
                if (kept) memcpy(line,layer.lit+size_t(i)*old*side,size_t(kept)*side);
                for (int j=kept;j<edge;++j) memcpy(line+j*side,day,side);
            }
        };
        copy(air,a);
        copy(sea,b);
        for (int i=1;i<edge-1;++i) for (int j=i<old-1?old-1:1;j<edge-1;++j) {
            bool wet=false;
            for (int x=0;x<4 && !wet;++x) for (int z=0;z<4;++z) {
                const auto s=surf[((i-1)*4+x)*4096+(j-1)*4+z];
                if ((s&7)==6 || (s&32)) { wet=true; break; }
            }
            auto* p=air.at(i,j);
            p[tr1::SECTOR_PIT]=wet ? 179 : 255;
            p[tr1::SECTOR_FLOOR]=wet ? 20 : 10;
            p[tr1::SECTOR_CEILING]=uint8_t(-126);
            if (wet) {
                p=sea.at(i,j);
                p[tr1::SECTOR_SKY]=253;
                p[tr1::SECTOR_CEILING]=20;
                p[tr1::SECTOR_FLOOR]=27;
            }
        }
        put(b,sea.data.data(),sea.light.data(),edge);
        put(a,air.data.data(),air.light.data(),edge);
        return true;
    }
    void close(uint8_t* rooms) {
        if (!active(rooms)) return;
        put(rooms+253*tr1::ROOM_STRIDE,air.original,air.lit,old);
        put(rooms+179*tr1::ROOM_STRIDE,sea.original,sea.lit,old);
    }
};
}
