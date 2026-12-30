// TR1 asks the two sectors themselves where they meet. Their signed byte
// heights cannot even reach the reservoir. During native LaraControl only,
// use a local vertical origin with the exact surface at zero clicks.
#pragma once
#include <cstring>
#include "game_tr1.h"

namespace trmod { namespace city { namespace wild {
struct WaterGrid {
    struct Saved { uint8_t* sector; uint8_t data[tr1::SECTOR_STRIDE]; };
    Saved saved[18];
    int count=0, line=0, bottom=0;
    int32_t* y=nullptr;
    bool owns(const void* p) const {
        for (int i=0;i<count;++i) if (saved[i].sector==p) return true;
        return false;
    }

    static uint8_t* centre(uint8_t* room,int x,int z,int& stride) {
        const auto number=[&](int offset) { return *reinterpret_cast<int16_t*>(room+offset); };
        const int i=(x-*reinterpret_cast<int32_t*>(room+tr1::ROOM_X))>>10;
        const int j=(z-*reinterpret_cast<int32_t*>(room+tr1::ROOM_Z))>>10;
        const int nz=number(tr1::ROOM_NZ);
        auto* grid=*reinterpret_cast<uint8_t**>(room+tr1::ROOM_SECTORS);
        if (!grid || i<1 || j<1 || i>=number(tr1::ROOM_NX)-1 || j>=nz-1) return nullptr;
        stride=nz*tr1::SECTOR_STRIDE;
        return grid+(i*nz+j)*tr1::SECTOR_STRIDE;
    }
    bool begin(uint8_t* rooms,int n,int x,int32_t& height,int z,int surface,int floor) {
        if (!rooms || n<=253 || count) return false;
        uint8_t* air=rooms+253*tr1::ROOM_STRIDE;
        uint8_t* water=rooms+179*tr1::ROOM_STRIDE;
        if (!(water[tr1::ROOM_FLAGS]&1) || (air[tr1::ROOM_FLAGS]&1)) return false;
        int stride[2];
        uint8_t* at[]={centre(air,x,z,stride[0]),centre(water,x,z,stride[1])};
        if (!at[0] || !at[1]) return false;
        for (int r=0;r<2;++r) for (int i=-1;i<=1;++i) for (int j=-1;j<=1;++j) {
            auto* s=at[r]+i*stride[r]+j*int(tr1::SECTOR_STRIDE);
            auto& a=saved[count++];
            a.sector=s;
            memcpy(a.data,s,sizeof a.data);
            s[0]=s[1]=0;
            s[tr1::SECTOR_PIT]=r ? 255 : 179;
            s[tr1::SECTOR_FLOOR]=r ? 126 : 0;
            s[tr1::SECTOR_SKY]=r ? 253 : 255;
            s[tr1::SECTOR_CEILING]=r ? 0 : uint8_t(-126);
        }
        y=&height;
        line=surface;
        bottom=floor-line;
        *y-=line;
        return true;
    }
    void end() {
        if (!count) return;
        *y+=line;
        while (count) {
            const auto& a=saved[--count];
            memcpy(a.sector,a.data,sizeof a.data);
        }
        y=nullptr;
    }
};
inline thread_local WaterGrid poolGrid;
} } }
