// Pence and permanent equipment live together. Only the control thread handles the book.
#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace trmod { namespace account {
constexpr int MaxPence=2000000000, MaxThings=128, MaxReceipts=16384;
enum Result { Bought, Owned, Short, NotNow, Paid, Already, Spent, Full };
struct Answer { Result result; int missing=0; };
using Bytes=std::vector<uint8_t>;
using Flags=std::set<std::string>;

struct Book {
    int pence=0;
    std::map<std::string,int> things;
    Flags receipts;
    // The new VEH1 image and the fingerprint we may replace. Empty after the garage catches up.
    Bytes garage;
    uint32_t before=0, size=0;
    int step(const std::string& name) const;
    Result earn(const std::string& receipt,int amount);
    Answer buy(const std::string& name,int level,int price);
    Answer spend(int price);
};

struct Store {
    Book book;
    std::wstring path;
    bool locked=true, memory=false;
    bool open(const std::wstring& file,int seed);
    bool commit(Book next);
    Result earn(const std::string& receipt,int amount);
    Answer buy(const std::string& name,int level,int price);
    Answer spend(int price);
};

// The same flag rides in .trh and the expedition story. A slot number would change at every save.
std::string life(Flags& flags,uint64_t fresh);
struct Payments {
    std::string current="life_0";
    std::map<std::string,int> due;
    void resume(Flags& flags,uint64_t fresh);
    Result pay(Store& store,Flags& flags,const std::string& name,int amount);
    int retry(Store& store,Flags& flags);
};

inline std::atomic<int>& published(){static std::atomic<int> n{-1};return n;}
inline int money(){return published().load();}
inline void format(wchar_t (&out)[32],int pence){
    if(pence<0)wcscpy_s(out,L"--");
    else swprintf_s(out,L"\u00a3%d.%02d",pence/100,pence%100);
}
Store& store();
void start();
void resume(Flags& flags,bool fresh);
Result reward(Flags& flags,const std::string& name,int amount);
void tick(Flags& flags,bool ko);
void changed(int paid=0);
bool spend(int pence);
bool earn(int pence);
bool dish(int day,int amount);
void trouble();
Result purchase(const std::string& thing,bool ko);
std::wstring quote(const std::string& thing,bool ko,bool inspect);
} }
