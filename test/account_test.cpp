#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <algorithm>
#include <cstdio>
#include "../src/account.h"
#include "../src/account_garage.h"
#include "../src/exchange.h"
#include "../src/own_things_counter.h"
#include "../src/kept_file.h"
#include "../src/quest.h"
#include "../src/quest_away.h"

static std::wstring lastNote;
namespace trmod {
void log(const char*,...){}
bool cfg_testing(){return false;}
void cfg_str(const wchar_t*,const wchar_t*,const wchar_t*,wchar_t*,int){}
namespace hud { void tell(const std::wstring& message){lastNote=message;} }
}
using namespace trmod;
using namespace trmod::account;

struct World:quest::World {
    Book b;
    Flags flags;
    bool flag(const std::string& name)const override{return flags.count(name)!=0;}
    bool has(int)const override{return false;}
    bool seen(const std::string&)const override{return false;}
    int owns(const std::string& name)const override{return b.step(name);}
    int money()const override{return b.pence;}
};
// A second process uses the same kept-file claim as the proxy, with a private test name.
static void two_games(const std::wstring& file){
    wchar_t exe[MAX_PATH]{},args[MAX_PATH*3]{},mark[80]{};
    swprintf_s(mark,L"Local\\TRR-Account-test-%lu",GetCurrentProcessId());
    assert(kept::claim(mark));
    assert(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    swprintf_s(args,L"\"%s\" \"%s\" \"%s\"",exe,mark,file.c_str());
    STARTUPINFOW si{};si.cb=sizeof si;
    PROCESS_INFORMATION pi{};
    assert(CreateProcessW(nullptr,args,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi));
    DWORD code=9;
    assert(WaitForSingleObject(pi.hProcess,10000)==WAIT_OBJECT_0);
    assert(GetExitCodeProcess(pi.hProcess,&code) && !code);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    Store still;
    assert(still.open(file,0) && still.book.pence==10505);
}

static void faults(const std::wstring& dir){
    auto file=dir+L"\\bad.bin";
    Store valid;
    assert(valid.open(file,37));
    assert(valid.earn("first",17)==Paid);
    Bytes saved,again;
    assert(kept::bytes(file,saved,1000)==1);
    for(int kind=0;kind<3;++kind){
        auto bad=saved;
        if(!kind)bad.pop_back();
        else if(kind==1)bad.back()^=3;
        else bad[4]=9;
        assert(kept::write(file,bad.data(),bad.size(),nullptr,0,false));
        Store broken;
        assert(!broken.open(file,1000) && broken.locked);
        assert(broken.book.pence==(kind==2?0:37));
        assert(broken.earn("",1)==NotNow && broken.spend(1).result!=Spent);
        assert(kept::bytes(file,again,1000)==1 && again==bad);
    }
    Book b;
    assert(b.earn("",MaxPence)==Paid && b.earn("",1)==Full);
    for(int i=0;i<MaxThings;++i)assert(b.buy(std::to_string(i),1,1).result==Bought);
    assert(b.buy("extra",1,1).result==Full && b.pence==MaxPence-MaxThings);
    b.pence=0;
    for(int i=0;i<MaxReceipts;++i)assert(b.earn(std::to_string(i),1)==Paid);
    assert(b.earn("extra",1)==Full && b.earn("0",1)==Already && b.earn("",1)==Paid);
}

// A completed write may be the very last instruction of the process. Reopen after every
// prefix, also between the two repair writes. Debit and reward in either order.
static void power(const std::wstring& dir){
    int runs=0;
    for(int order:{-1,1})for(int cut=0;cut<=6;++cut)for(bool cutRepair:{false,true}){
        auto stem=dir+L"\\cut"+std::to_wstring(++runs);
        auto file=stem+L".bin";
        Garage garage;
        garage.path=stem+L".veh";
        veh::GarageData g;
        assert(garage.read(g));
        g.pence=11111;
        assert(garage.save(g));
        Store s;
        assert(migrate(s,garage,file,L"") && s.book.pence==11233);
        int want=11233;
        for(int k=0;k<2;++k){
            int part=cut-k*3;
            if(part<=0)break;
            assert(garage.read(g));
            int amount=order*(k? -400:400);
            g.trial_medals[k]=uint8_t(k+1);g.best_trial_ticks[k]=700-k;
            assert(garage.prepare(s,g,amount));
            want+=amount;
            if(part<2)break;
            veh::GarageData disk;
            assert(garage.read(disk) && garage.apply(s,disk));
            if(part<3)break;
            assert(garage.finish(s));
        }
        if(cutRepair){
            Store restarted;
            assert(restarted.open(file,-1));
            if(!restarted.book.garage.empty()){
                veh::GarageData disk;
                assert(garage.read(disk) && garage.apply(restarted,disk));
                assert(CreateDirectoryW((file+L".tmp").c_str(),nullptr));
                assert(!garage.finish(restarted) && !restarted.book.garage.empty());
                assert(RemoveDirectoryW((file+L".tmp").c_str()));
                // A different payment before the interruption must retain the same repair note.
                assert(restarted.earn("other",1)==Paid);++want;
            }
        }
        for(int i=0;i<2;++i){
            Garage again;again.path=garage.path;
            Store restarted;
            assert(migrate(restarted,again,file,L"") && restarted.book.garage.empty());
            assert(restarted.book.pence==want);
            assert(again.read(g) && g.pence==11111);
            assert(g.trial_medals[0]==(cut>0?1:0) && g.trial_medals[1]==(cut>3?2:0));
        }
    }
    printf("account: %d interrupted garage and repair histories passed\n",runs);
}

static void random_operations(const std::wstring& dir){
    // Independent arithmetic: credit - paid out, without using amounts returned by the implementation.
    unsigned seed=104729;
    auto roll=[&](unsigned n){seed=seed*1664525u+1013904223u;return (seed>>8)%n;};
    const auto path=dir+L"\\random.bin";
    Store s;
    assert(s.open(path,122));
    int64_t credit=122,spent=0;
    int steps[50]{};
    bool collected[320]{};
    exchange::Exchange coins;
    for(int n=0;n<10000;++n){
        auto& b=s.book;
        int price=1+roll(10000), id=roll(50), step=1+roll(5);
        unsigned op=roll(6);
        if(op==0 || op==1){
            int receipt=roll(320);
            auto key=op?std::to_string(receipt):std::string();
            bool paid=!op || !collected[receipt];
            assert(b.earn(key,price)==(paid?Paid:Already));
            if(paid)credit+=price;
            if(op)collected[receipt]=true;
        }else if(op==2){
            auto expected=steps[id]>=step?Owned:credit-spent<price?Short:Bought;
            auto a=b.buy(std::to_string(id),step,price);
            assert(a.result==expected);
            if(expected==Short)assert(a.missing==price-(credit-spent));
            if(expected==Bought){steps[id]=step;spent+=price;}
        }else{
            auto expected=credit-spent>=price?Spent:Short;
            assert(b.spend(price).result==expected);
            if(expected==Spent){
                spent+=price;
                coins.change(b.pence,price);
            }
        }
        coins.change(b.pence);
        assert(coins.purse()<=b.pence && coins.purse()>=0 && b.pence==credit-spent);
        if(n%100==99){
            assert(s.commit(s.book) && s.open(path,-1) && s.book.pence==credit-spent);
            for(int j=0;j<50;++j)assert(s.book.step(std::to_string(j))==steps[j]);
        }
    }
    printf("account: 10000 operations, 100 reopenings, %lldp in - %lldp out = %dp\n",credit,spent,s.book.pence);
}

static void without_vehicles(){
    start();
    assert(money()==25122);
    Flags f;
    resume(f,true);
    assert(reward(f,"commission",8000)==Paid && money()==33122);
    tick(f,false);
    assert(lastNote.find(L"Paid")!=std::wstring::npos);
    assert(reward(f,"commission",8000)==Already && money()==33122);
    assert(earn(50) && spend(71) && money()==33101);
    assert(purchase("reel",false)==NotNow);
    assert(purchase("bottle",false)==Bought && money()==25101);
    assert(purchase("bottle",true)==Owned && money()==25101);
    assert(purchase("torch",false)==Bought && money()==15601 && halogen);
    assert(purchase("torch",true)==Owned && money()==15601);
    assert(spend(8001) && money()==7600);
    assert(quote("bottle",false,false).find(L"4.00 short")!=std::wstring::npos);
}

int wmain(int argc,wchar_t** argv){
    if(argc==3){
        kept::second()=!kept::claim(argv[1]);
        Store other;
        assert(kept::second() && other.open(argv[2],0) && other.book.pence==10505);
        assert(other.earn("",2)==NotNow && other.spend(10).result==NotNow);
        assert(other.buy("reel",1,12).result==NotNow);
        return 0;
    }
    wchar_t root[MAX_PATH]{};
    assert(GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH));
    std::wstring file=std::wstring(root)+L"\\Account.bin";
    assert(wcsstr(root,L"account_test"));
    Store s;
    assert(s.open(file,3));
    assert(s.buy("bottle",1,8000).missing==7997);
    assert(s.spend(4).result==Short && s.spend(-1).result==NotNow);
    quest::Script script;
    quest::parse("[talk test]\non = auto\nwhen = !owns bottle, money>=80\ndo = pay 80\ndo = buy bottle\n"
                 "[talk test2]\non = auto\nwhen = owns bottle:2, !money>=80\ndo = set done\n","purse.quest",script,false);
    assert(script.talks.size()==2);
    auto& t=script.talks[0];
    assert(t.actions.size()==2 && t.actions[0].kind==quest::Action::kPay && t.actions[1].kind==quest::Action::kBuy);
    World w;
    w.b.pence=7999;
    assert(!holds(t.when,w));
    ++w.b.pence;
    assert(holds(t.when,w));
    assert(w.b.buy(t.actions[1].arg,1,8000).result==Bought);
    assert(!holds(t.when,w) && !holds(script.talks[1].when,w));
    w.b.things["bottle"]=2;
    assert(holds(script.talks[1].when,w));

    quest::Away peru;
    Payments first;
    first.resume(peru.flags,401);
    auto returned=quest::unpack(quest::pack(peru));
    assert(!returned.set);
    quest::begun_in_peru(returned);
    first.resume(returned.flags,402);
    assert(first.current=="life_401");
    quest::Away home;
    Payments q;
    q.resume(home.flags,42);
    auto old=quest::pack(home);
    assert(CreateDirectoryW((file+L".tmp").c_str(),nullptr));
    assert(q.pay(s,home.flags,t.id,8000)==NotNow && s.book.pence==3);
    assert(s.buy("bottle",1,1).result==NotNow && !s.book.step("bottle"));
    assert(s.spend(2).result==NotNow && s.book.pence==3);
    auto back=quest::unpack(quest::pack(home));
    Payments resumed;
    resumed.resume(back.flags,0);
    assert(RemoveDirectoryW((file+L".tmp").c_str()));
    assert(resumed.retry(s,back.flags)==8000 && resumed.retry(s,back.flags)==0);
    assert(q.retry(s,home.flags)==0);
    assert(s.buy("bottle",1,8000).result==Bought);
    assert(s.buy("bottle",1,8000).result==Owned);
    assert(q.pay(s,home.flags,"@encore",2500)==Paid);
    Store next;
    assert(next.open(file,9999) && next.book.pence==2503 && next.book.step("bottle")==1);
    home=quest::unpack(old);
    q.resume(home.flags,999);
    assert(q.pay(next,home.flags,t.id,8000)==Already && q.pay(next,home.flags,"@encore",2500)==Already);
    Flags another;
    q.resume(another,43);
    assert(q.pay(next,another,t.id,8000)==Paid);
    assert(next.earn("",1)==Paid && next.earn("",1)==Paid && next.book.pence==10505);
    Garage garage;
    garage.path=std::wstring(root)+L"\\Garage.bin";
    auto coins=std::wstring(root)+L"\\Kingsmere.bin";
    auto other=std::wstring(root)+L"\\Imported.bin";
    veh::GarageData g;
    assert(garage.read(g));
    g.pence=56789;
    g.trial_medals[0]=1;g.best_trial_ticks[0]=888;
    assert(garage.save(g));
    exchange::Exchange x;
    x.give(exchange::C20);
    exchange::seal(x.s);
    assert(kept::write(coins,&x.s,sizeof x.s));
    Store owner;
    assert(CreateDirectoryW((other+L".tmp").c_str(),nullptr));
    assert(!migrate(owner,garage,other,coins) && owner.locked);
    assert(garage.read(g) && g.pence==56789);
    assert(RemoveDirectoryW((other+L".tmp").c_str()));
    assert(migrate(owner,garage,other,coins) && owner.book.pence==56931);
    assert(garage.read(g));
    g.trial_medals[0]=2;g.best_trial_ticks[0]=777;
    assert(garage.write(owner,g,10000));
    assert(garage.read(g) && g.pence==56789 && g.trial_medals[0]==2);
    g.trial_medals[1]=1;g.best_trial_ticks[1]=785;
    assert(garage.write(owner,g,-500));
    assert(owner.spend(1).result==Spent);
    x.change(owner.book.pence,1);
    assert(x.purse()==142);
    assert(owner.spend(171).result==Spent);
    x.change(owner.book.pence,171);
    assert(x.purse()>=50 && x.purse()<=owner.book.pence);
    assert(migrate(owner,garage,other,coins) && owner.book.pence==66259);
    assert(garage.read(g) && g.pence==56789 && g.trial_medals[1]==1);
    x.change(3);
    assert(x.purse()<=3);
    x.s.purse[exchange::C2]=5;
    x.change(-1);
    assert(x.purse()==10);
    x.change(10);
    assert(x.purse()==10 && x.s.purse[exchange::C10]==1);
    Book kit;
    kit.pence=40000;
    equip(kit);
    assert(!halogen && !bottle && !reel && line(30)==30);
    for(auto& item:stock)assert(kit.buy(item.id,item.step,item.price).result==Bought);
    equip(kit);
    assert(line(22)==22 && line(30)==42 && halogen && bottle);
    Breath breath;
    int16_t air=1800;
    for(int i=0;i<3600;i++){int before=air;--air;breath.assist(before,air,true);}
    assert(air==0);
    Book legacy;
    legacy.things["mantle"]=1;
    equip(legacy);
    assert(halogen && legacy.buy("torch",1,9500).result==Owned && legacy.things.size()==1);
    puts("account: 3600 breaths, old purchase honoured, 42 m reel passed");
    for(const auto* lang:{L"en",L"ko"}){
        quest::Script town;
        quest::load_dir(L"laras_home\\quests",lang,town);
        for(auto& e:town.problems)puts(e.c_str());
        assert(town.problems.empty());
        World visitor;
        visitor.b.pence=7600;
        equip(visitor.b);
        assert(display(false)==11);
        assert(quest::pick(town,0,quest::Trigger::kUse,"shop_line",visitor)<0);
        assert(quest::pick(town,0,quest::Trigger::kUse,"shop_light",visitor)>=0);
        assert(visitor.b.buy("bottle",1,8000).missing==400);
        visitor.flags={"line_owned","line_rope"};
        visitor.b.pence=40000;
        assert(display(true)==15);
        for(auto& item:stock){
            const double px=19.3,z=(benchZ+item.place)/1024.;
            int chosen=-1;
            for(auto& zone:town.zones){
                if(px<zone.x0 || px>zone.x1 || z<zone.z0 || z>zone.z1 || benchY<zone.y0 || benchY>zone.y1)continue;
                chosen=quest::pick(town,0,quest::Trigger::kUse,zone.id,visitor);
                if(chosen>=0)break;
            }
            assert(chosen>=0);
            auto& talk=town.talks[chosen];
            assert(talk.file=="shop.quest" && talk.lines.size()==1 && talk.lines[0].speaker=="line_sails");
            assert(std::any_of(talk.lines[0].text.begin(),talk.lines[0].text.end(),[](wchar_t ch){return ch>=0xac00 && ch<=0xd7a3;})==(*lang==L'k') && !talk.lines[0].words.empty());
            assert(talk.camera==quest::Shot::kNone && talk.actions.size()==1);
            assert(talk.actions[0].kind==quest::Action::kBuy && talk.actions[0].arg==item.id);
            assert(visitor.b.buy(item.id,item.step,item.price).result==Bought);
            equip(visitor.b);
            assert(!(display(true)&(1u<<unsigned(item.model))));
            assert(quest::pick(town,0,quest::Trigger::kUse,talk.target,visitor)<0);
        }
        assert(display(true)==0 && visitor.b.pence==7415);
    }
    puts("account: both languages, four walking positions, stock and prerequisites passed");
    puts("account: migration, medal, debit, odd change and replay passed");
    two_games(file);
    faults(root);
    power(root);
    random_operations(root);
    without_vehicles();
    puts("account: second process, damage, newer version, limits and vehicles off passed");
    puts("account: quest grammar, lost write, saved debt, two lives and replay passed");
}
