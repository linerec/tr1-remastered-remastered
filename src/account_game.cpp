#include "common.h"
#include "account.h"
#include "own_things.h"
#include "shore_life.h" // JOY flats
#include "hook_kept.h"
#include "hud.h"
#include "account_garage.h"

namespace trmod { namespace account {
namespace {
Store purse;
Payments claims;
bool warning=false;
uint64_t retryAt=0;
int paid=0,delta=0;
const Thing* fittedNow=nullptr;
}
void trouble(){
    static bool told=false;
    if(!told){warning=told=true;log("account: unavailable, held, damaged or newer. No payment promised.");}
}
Store& store(){return purse;}
void start(){
    auto& garage=workshop();
    wchar_t root[MAX_PATH]{};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(!n || n>=MAX_PATH-48){trouble();return;}
    const std::wstring dir=std::wstring(root)+L"\\TRR";
    garage.path=dir+L"\\Garage.bin";
    if(cfg_testing()){
        wchar_t path[MAX_PATH]{};
        cfg_str(L"vehicles",L"test_garage_file",L"",path,MAX_PATH);
        if(*path){
            garage.overridePath=path;
            veh::GarageData check;
            if(!garage.read(check) || !migrate(purse,garage,garage.overridePath+L".account",L""))trouble();
        }else{
            purse.memory=true;purse.locked=false;purse.book.pence=veh::kStartPence+122;
            garage.path.clear();
        }
    }else{
        if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS){trouble();return;}
        if(!migrate(purse,garage,dir+L"\\Account.bin",dir+L"\\Kingsmere.bin"))trouble();
    }
    equip(purse.book);
    shore::collection(purse.book); // JOY flats
    published()=purse.locked && !purse.book.pence?-1:purse.book.pence;
}
void resume(Flags& flags,bool fresh){
    FILETIME now{};
    if(fresh)GetSystemTimeAsFileTime(&now);
    claims.resume(flags,(uint64_t(now.dwHighDateTime)<<32)|now.dwLowDateTime);
}
void changed(int credit){
    delta+=purse.book.pence-published().exchange(purse.book.pence);
    paid+=credit;
}
Result reward(Flags& flags,const std::string& name,int amount){
    const auto r=claims.pay(purse,flags,name,amount);
    if(r==Paid)changed(amount);
    if(r==Full)log("account: receipt table, name or balance full. Still due: %s",name.c_str());
    if(r!=Paid && r!=Already)trouble();
    return r;
}
bool earn(int price){
    const auto r=purse.earn("",price);
    if(r==Paid)changed(price);
    else trouble();
    return r==Paid;
}
bool dish(int day,int amount){
    const auto r=purse.earn("@dish/"+std::to_string(day),amount);
    if(r==Paid)changed(amount);
    else if(r!=Already)trouble();
    return r==Paid;
}
bool spend(int price){
    auto a=purse.spend(price);
    if(a.result==Spent)changed();
    if(a.result==NotNow)trouble();
    return a.result==Spent;
}
void tick(Flags& flags,bool ko){
    if(!claims.due.empty() && !purse.locked && !kept::second() && GetTickCount64()>=retryAt){
        retryAt=GetTickCount64()+2000;
        if(int n=claims.retry(purse,flags))changed(n);
    }
    if(warning){
        warning=false;
        hud::tell(ko?L"\uacc4\uc88c\ub97c \uc800\uc7a5\ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.":L"Cannot save the account. Check the file or free space.");
    }else if(delta || paid || fittedNow){
        wchar_t total[32],amount[32],line[128];
        format(total,money());format(amount,paid?paid:abs(delta));
        swprintf_s(line,L"%s%s    %s",paid?(ko?L"\uc785\uae08 ":L"Paid "):delta>0?L"+":L"-",amount,total);
        if(fittedNow && !paid){
            format(amount,fittedNow->price);
            swprintf_s(line,L"%s    -%s    %s",ko?fittedNow->ko:fittedNow->en,amount,total);
        }
        fittedNow=nullptr;
        hud::tell(line);
        delta=paid=0;
    }
}
std::wstring quote(const std::string& id,bool ko,bool inspect){
    const auto* t=find(id);
    if(!t)return {};
    wchar_t price[32];format(price,t->price);
    if(inspect)return std::wstring(L"   ")+price;
    if(purse.locked || kept::second())return ko?L"\uacc4\uc0b0 \ubd88\uac00   {back} \ub098\uac00\uae30":L"Till closed   {back} Leave";
    if(money()<t->price){
        wchar_t gap[32];format(gap,t->price-money());
        return std::wstring(gap)+(ko?L" \ubd80\uc871   {use} \ub3c4\ub77c\uc5d0\uac8c \ubb3b\uae30   {back} \ub098\uac00\uae30":L" short   {use} Ask Dora   {back} Leave");
    }
    return std::wstring(ko?L"{use} \uad6c\ub9e4  ":L"{use} Buy  ")+price+(ko?L"    {back} \ub098\uac00\uae30":L"    {back} Leave");
}
Result purchase(const std::string& id,bool ko){
    auto t=find(id);
    if(!t || purse.locked || kept::second() || (t->needs==LongRope && (!hook_kept::has() || !hook_kept::rope())))return NotNow; // JOY torch
    auto a=purse.buy(id,t->step,t->price);
    if(a.result==Bought){equip(purse.book);fittedNow=t;changed();}
    else if(a.result==Short){
        wchar_t gap[32],line[128];format(gap,a.missing);
        swprintf_s(line,ko?L"%s \ubd80\uc871\ud558\ub124\uc694. \ub9e1\uc544 \ub458\uac8c\uc694.":L"Just %s short. I'll put it by for you.",gap);
        hud::tell(line);
    }else if(a.result!=Owned){
        if(a.result==Full)log("account: things table full");
        trouble();
    }
    return a.result;
}
} }
