#pragma once
#include <string>
#include <atomic>
#include <cstdint>
namespace trmod { namespace account {
// These switches are a read-only view of the book for gear used in both engines.
inline std::atomic<bool> bottle{},halogen{},reel{},tables{};
enum Needs { None, LongRope };
enum Model { Cylinder, Torch, Drum, Booklet };
struct Thing { const char* id; int step,price; Needs needs; const wchar_t *en,*ko; std::atomic<bool>* fitted; Model model; float place; };
constexpr Thing stock[]={
    {"bottle",1,8000,None,L"Spare air",L"\ube44\uc0c1\uc6a9 \uacf5\uae30\ud1b5",&bottle,Cylinder,-307},
    {"torch",1,9500,None,L"Halogen torch",L"\ud560\ub85c\uac90 \uc190\uc804\ub4f1",&halogen,Torch,0},
    {"reel",1,15000,LongRope,L"Deep-water reel",L"\uc2ec\ud574\uc6a9 \ub9b4",&reel,Drum,307},
    {"tables",1,85,None,L"Tide Tables 1997, Port of Kingsmere",L"1997\ub144 \ud0b9\uc2a4\ubbf8\uc5b4\ud56d \uc870\uc11d\ud45c",&tables,Booklet,644}
};
template<class Book> void equip(const Book& b){
    for(auto& t:stock)*t.fitted=b.step(t.id)>=t.step;
}
inline float line(float metres){return reel && metres>=30.f?42.f:metres;}
struct Breath {
    bool extra=false;
    void assist(int before,int16_t& now,bool underwater){
        if(!bottle || !underwater || before<=0 || now<0 || before-now!=1){extra=false;return;}
        extra=!extra;
        if(extra)++now;
    }
};
int air_before();
void air_after(int before);
inline const Thing* find(const std::string& id){
    for(auto& t:stock)if(id==t.id)return &t;
    return nullptr;
}
} }
