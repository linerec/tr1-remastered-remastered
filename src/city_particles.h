// Spoken endings after a filled Korean slot. Work back to the last syllable.
#pragma once
#include <cwchar>
#include <cstddef>
namespace trmod { namespace small {
inline void particle(const wchar_t* s,size_t a,wchar_t* w){
    int z=0;
    for(size_t i=a;i-- > 0;){
        const wchar_t c=s[i];
        if(c>=0xAC00 && c<=0xD7A3){z=(c-0xAC00)%28;break;}
        if(c>=L'0' && c<=L'9'){static const int k[10]={21,8,0,16,0,0,1,8,8,0};z=k[c-L'0'];break;}
        if((c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z')){z=std::wcschr(L"aeiouyrwAEIOUYRW",c)?0:c==L'l'||c==L'L'?8:4;break;}
    }
    if(!std::wcscmp(w,L"\uc73c\ub85c")){
        if(!z || z==8){w[0]=L'\ub85c';w[1]=0;}
    }else if(!z){
        if(!std::wcscmp(w,L"\uc740"))w[0]=L'\ub294';
        else if(!std::wcscmp(w,L"\uc774"))w[0]=L'\uac00';
        else if(!std::wcscmp(w,L"\uc744"))w[0]=L'\ub97c';
        else if(!std::wcscmp(w,L"\uacfc"))w[0]=L'\uc640';
        else if(w[0]==L'\uc774' && w[1]){
            std::wmemmove(w,w+1,std::wcslen(w));
            if(w[0]==L'\uc5c8')w[0]=L'\uc600';
            else if(!std::wcscmp(w,L"\uc5d0\uc694"))w[0]=L'\uc608';
        }
    }
}
} }
