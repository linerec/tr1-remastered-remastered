#pragma once
#include "flats.h"
#include <atomic>
#include <string>
namespace trmod::shore {
struct Row { char name[16]; unsigned first,count; };
struct Instance { float x,y,z,yaw,size,move,air,beat; };
struct Group { Row row; std::vector<Instance> members; };
struct Visitor { float x,y,z; };
struct View {
    int day; float hour,time,sea;
    Visitor eye,her;
    float sunX,sunZ;
    Visitor dogs[16]; int count;
};
struct Find { int day=-1,id=-1; float x=0,y=0,z=0; };
bool open(const city::File&);
void close();
void dog(float x,float y,float z);
const std::vector<Group>& gather(const flats::Bed&,View);
Find closest();
void turn(Find);
void spray(float x,float z,float dx,float dz);
extern const char *vertex,*fragment;
inline std::atomic<unsigned> kept{};
struct Shell { const char *model,*id; const wchar_t *en,*ko; };
inline constexpr Shell shells[]={
    {"cockle","shell_cockle",L"Common cockle",L"\uaf2c\ub9c9"},
    {"razor","shell_razor",L"Razor shell",L"\ub9db\uc870\uac1c"},
    {"tellin","shell_tellin",L"Thin tellin",L"\ubd84\ud64d\uc811\uc2dc\uc870\uac1c"},
    {"mussel","shell_mussel",L"Blue mussel",L"\ud64d\ud569"},
    {"limpet","shell_limpet",L"Common limpet",L"\uc0bf\uac13\uc870\uac1c"},
    {"whelk","shell_whelk",L"Dog whelk",L"\ubfd4\uace0\ub465"},
    {"periwinkle","shell_winkle",L"Periwinkle",L"\ucd1d\uc54c\uace0\ub465"},
    {"scallop","shell_scallop",L"Queen scallop",L"\uac00\ub9ac\ube44"},
    {"oyster","shell_oyster",L"Native oyster",L"\uad74"},
    {"top_shell","shell_top",L"Painted top shell",L"\ubc24\uace0\ub465"},
    {"slipper","shell_slipper",L"Slipper limpet",L"\ubc30\uace0\ub465"},
    {"clam","shell_clam",L"Venus clam",L"\ubc31\ud569\uc870\uac1c"}
};
template<class Book> inline void collection(const Book& b) {
    unsigned mask=0;
    for(unsigned i=0;i<12;i++) if(b.step(shells[i].id)) mask|=1u<<i;
    kept=mask;
}
enum Task { Fork,Rake,Push,Search,Draw,Ride };
struct Shift { Task job; float v,start,end,reach; const char* what; };
constexpr Shift shifts[]={                          // (between the groynes: city_beach.cpp, post)
    {Fork,18,6,16,83,"I'm digging bait for tonight."},
    {Fork,35.6f,7,18,92,"There's another cast."},
    {Rake,54,8,17,104,"I'm after cockles."},
    {Push,70,8,18,158,"I'm pushing for shrimps."},
    {Search,46,9,18,96,"Someone lost a ring here."},
    {Draw,59,10,18,69,"It'll go with the next tide."},
    {Ride,14,5,8,133,"We come down before breakfast."}
};
struct Work { float x,z,yaw; bool walking; };
using Floor=float(*)(float,float);
bool position(Work&,const Shift&,float wall,int day,float hour,float time,float water,Floor);
}
