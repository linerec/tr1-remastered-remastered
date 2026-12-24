// Extra collision shapes for the first Kingsmere file. Dimensions are local
// TR units (Y up, Z toward the front). Named models only: the table order is
// not stable, and a body supplied by a later pack always takes precedence.
#pragma once
#include <cstring>
#include <cstddef>
#include <cstdint>
namespace trmod { namespace fittings {
struct Fit {
    const char* name;
    int hx, height, hz, x, z;
    bool cylinder;
    unsigned material;
};
constexpr unsigned wood=9, steel=10, brick=8;
constexpr Fit table[] = {
    // Steps and eaves lie outside the boarded part of the hut.
    {"beach_hut",404,1120,504,0,0,false,wood},
    {"chimney_pot",55,223,55,0,0,true,brick},
    {"rooflight",178,307,168,0,-169,false,steel},
    {"aerial",17,1260,17,0,0,true,steel},
    {"capstan",264,488,264,0,0,true,steel},
    {"buffer_stop",490,660,483,106,0,false,steel},
    {"signal_clear",65,2700,65,0,0,true,steel},
    {"signal_stop",65,2700,65,0,0,true,steel},
    {"signal_two",65,2700,65,0,0,true,steel},
    {"trunks_a",794,675,258,-182,0,false,wood},
    {"trunks_b",821,675,258,-165,0,false,wood},
    {"mail_bags",526,348,391,120,-32,false,wood},
    {"nod_letter_box",56,577,82,3,10,false,steel},
    {"ship_bench",381,362,124,0,-24,false,wood},
    {"ship_chair_a",137,373,130,0,-8,false,wood},
    {"ship_chair_b",137,373,130,0,-8,false,wood},
    {"ship_chair_c",137,373,130,0,-8,false,wood},
    {"ship_wicker",146,359,146,0,-12,true,wood},
    {"ship_tea",154,359,154,0,0,true,wood},
    {"ship_table_4",235,446,454,0,0,false,wood},
    {"ship_table_6",412,446,454,0,0,false,wood},
    {"ship_table_8",560,446,454,0,0,false,wood},
    {"ship_vent",132,674,132,0,0,true,steel},
    {"ship_cowl",161,1580,161,0,0,true,steel},
    {"ship_fan",326,834,326,0,0,true,steel},
    {"ship_bitts",404,365,124,0,0,false,steel},
    {"ship_capstan",321,572,321,0,0,true,steel},
    {"ship_hatch",857,413,1102,0,0,false,steel}
};

template<class Rows, class Parts>
size_t supplement(const char* names, size_t bytes, bool liner, Rows& rows, Parts& parts) {
    if (!names || !bytes || bytes > 1024*1024 || parts.size() > 1000000) return 0;
    const char *end=names+bytes, *cursor=names;
    // A malformed name stream must not shift any of the following models.
    for (size_t i=0;i<rows.size();++i) {
        const auto* zero=static_cast<const char*>(std::memchr(cursor,0,size_t(end-cursor)));
        if (!zero || zero==cursor) return 0;
        cursor=zero+1;
    }
    size_t added=0;
    cursor=names;
    for (auto& row : rows) {
        const char* name=cursor;
        cursor+=std::strlen(cursor)+1;
        if (row.kind || row.parts || (!liner && !std::strncmp(name,"ship_",5))) continue;
        for (const auto& f : table) {
            if (std::strcmp(f.name,name)) continue;
            typename Parts::value_type p{};
            p.shape=f.cylinder?1:0;
            p.share=1.f;
            p.half[0]=float(f.hx);p.half[1]=.5f*f.height;p.half[2]=float(f.hz);
            p.mid[0]=float(f.x);p.mid[1]=p.half[1];p.mid[2]=float(f.z);
            row.first=uint32_t(parts.size());
            row.kind=1; row.parts=1; row.matter=uint8_t(f.material);
            row.flags=0; row.mass=200.f; row.friction=.7f; row.bounce=.08f; row.snap=0;
            for(int i=0;i<3;++i){row.half[i]=p.half[i];row.mid[i]=p.mid[i];}
            parts.push_back(p); ++added;
            break;
        }
    }
    return added;
}
}} // namespace trmod::fittings
