// The names are those in townsfolk/world.txt. Include here only, C++17.
#pragma once
#include <cstring>
#include <cstdint>
namespace trmod { namespace world {
struct Aspect { const char *name; const wchar_t *en, *ko; const char *sources; };
struct Role { const char *name; int least, most; const char *condition; };
struct Event {
    const char *name, *classes, *deeds, *odd, *raises, *breaks, *to;
    int first, count; // kRoles[first..first+count), * means 0..14
    int inner, outer, lasts, most, tells; // far is -1,-1
    const wchar_t *en, *ko;
};
struct Purpose { const char *name, *from, *to, *want, *cost, *when, *moves, *done, *stop; };
struct Move { const char *name, *replies; };
struct Style { const char *name, *when, *step[4]; };
struct Line { const char *key, *tone, *cond; const wchar_t *en, *ko; };
#include "city_world_words.inl"
inline bool has(const char* list,const char* name) {
    const auto n=std::strlen(name);
    if(!n)return false;
    for(auto p=list;(p=std::strstr(p,name));++p)
        if((p==list || p[-1]==' ') && (!p[n] || p[n]==' '))return true;
    return false;
}
template<class Table> inline auto find(const Table& entries,const char* name)->decltype(&entries[0]){
    for(const auto& e:entries)if(!std::strcmp(e.name,name))return &e;
    return nullptr;
}
inline const Event* event(const char* name){return find(kEvents,name);}
// Exact key e.g. "street into_the_water teller tell.what". Lines of one key are contiguous.
inline const Line* lines(const char* key,int& count){
    int a=0,b=int(sizeof kLines/sizeof *kLines);
    while(a<b){int m=(a+b)/2;if(std::strcmp(kLines[m].key,key)<0)a=m+1;else b=m;}
    count=0;
    while(a+count<int(sizeof kLines/sizeof *kLines) && !std::strcmp(kLines[a+count].key,key))++count;
    return count?kLines+a:nullptr;
}
} }
