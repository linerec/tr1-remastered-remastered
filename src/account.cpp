#include "account.h"
#include "kept_file.h"
#include <cstring>
#include <utility>

namespace trmod { namespace account {
namespace {
constexpr unsigned magic=0x31524341, version=1, most=8*1024*1024;
bool name_ok(const std::string& s){
    return !s.empty() && s.size()<=255 && s.find_first_of("\0\r\n",0,3)==std::string::npos;
}
uint32_t sum(const Bytes& v){
    uint32_t h=2166136261u;
    for(size_t i=0;i<v.size();++i)if(i<8 || i>=12)h=(h^v[i])*16777619u;
    return h;
}
Bytes encode(const Book& b){
    Bytes v;
    auto put=[&](uint32_t n){for(int i=0;i<4;++i)v.push_back(uint8_t(n>>(8*i)));};
    auto word=[&](const std::string& s){v.push_back(uint8_t(s.size()));v.insert(v.end(),s.begin(),s.end());};
    put(magic);put(version);put(0);put(b.pence);put(uint32_t(b.things.size()));put(uint32_t(b.receipts.size()));
    for(const auto& t:b.things){word(t.first);put(t.second);}
    for(const auto& r:b.receipts)word(r);
    put(b.before);put(b.size);put(uint32_t(b.garage.size()));
    v.insert(v.end(),b.garage.begin(),b.garage.end());
    uint32_t check=sum(v);
    std::memcpy(v.data()+8,&check,4);
    return v;
}
bool decode(const Bytes& v,Book& b){
    size_t at=0;
    auto get=[&](){uint32_t n=0;if(v.size()-at>=4){std::memcpy(&n,v.data()+at,4);at+=4;}return n;};
    auto word=[&](){
        if(at>=v.size())return std::string();
        const size_t n=v[at++];
        if(n>v.size()-at)return std::string();
        at+=n;
        return std::string(reinterpret_cast<const char*>(v.data()+at-n),n);
    };
    if(v.size()<24 || get()!=magic || get()!=version || get()!=sum(v))return false;
    const unsigned p=get(), n=get(), m=get();
    if(p>MaxPence || n>MaxThings || m>MaxReceipts)return false;
    b.pence=int(p);
    for(unsigned i=0;i<n;++i){
        auto s=word();unsigned step=get();
        if(!name_ok(s) || !step || step>65535 || !b.things.emplace(s,int(step)).second)return false;
    }
    for(unsigned i=0;i<m;++i){
        auto s=word();
        if(!name_ok(s) || !b.receipts.insert(s).second)return false;
    }
    if(v.size()-at<12)return false;
    b.before=get();b.size=get();
    const auto length=get();
    if(length>8192 || v.size()-at!=length)return false;
    b.garage.assign(v.begin()+at,v.end());
    return true;
}
std::string owed(const std::string& key,int n){return "due_"+std::to_string(n)+"_"+key;}
}

int Book::step(const std::string& name) const{
    auto i=things.find(name);
    // JOY torch: honour the old purchase without changing a player's book.
    if(i==things.end() && name=="torch")i=things.find("mantle");
    return i==things.end()?0:i->second;
}
Result Book::earn(const std::string& receipt,int amount){
    if(amount<=0)return NotNow;
    if(!receipt.empty() && receipts.count(receipt))return Already;
    if(amount>MaxPence-pence)return Full;
    if(!receipt.empty()){
        if(receipts.size()>=MaxReceipts || !name_ok(receipt))return Full;
        receipts.insert(receipt);
    }
    pence+=amount;
    return Paid;
}
Answer Book::spend(int price){
    if(price<=0)return {NotNow};
    if(price>pence)return {Short,price-pence};
    pence-=price;
    return {Spent};
}
Answer Book::buy(const std::string& name,int level,int price){
    if(!name_ok(name) || level<1 || level>65535 || price<=0)return {NotNow};
    if(step(name)>=level)return {Owned};
    if(!step(name) && things.size()>=MaxThings)return {Full};
    const auto a=spend(price);
    if(a.result!=Spent)return a;
    things[name]=level;
    return {Bought};
}

bool Store::open(const std::wstring& file,int seed){
    *this=Store{};
    path=file;
    Bytes v;
    // Keep the damaged original in place. Never interpret it as a first start.
    const int found=kept::bytes(file,v,most);
    if(found<0 || file.empty())return false;
    if(found){
        Book b;
        if(!decode(v,b)){
            uint32_t tag=0,ver=0;
            if(v.size()>=8){std::memcpy(&tag,v.data(),4);std::memcpy(&ver,v.data()+4,4);}
            if(tag==magic && ver>version)return false;
            Book backup;
            if(kept::bytes(file+L".old",v,most)==1 && decode(v,backup))book=std::move(backup);
            return false;
        }
        book=std::move(b);
        locked=false;
        return true;
    }
    if(kept::bytes(file+L".old",v,most)!=0 || seed<0 || seed>MaxPence)return false;
    locked=false;
    if(kept::second()){book.pence=seed;return true;}
    Book first;first.pence=seed;
    if(commit(std::move(first)))return true;
    locked=true;
    return false;
}
bool Store::commit(Book next){
    if(locked || kept::second())return false;
    if(!memory){
        auto v=encode(next);
        if(!kept::write(path,v.data(),v.size()))return false;
    }
    book=std::move(next);
    return true;
}
Result Store::earn(const std::string& receipt,int amount){
    Book b=book;
    const auto r=b.earn(receipt,amount);
    return r==Paid && !commit(std::move(b))?NotNow:r;
}
Answer Store::buy(const std::string& name,int level,int price){
    Book b=book;
    const auto a=b.buy(name,level,price);
    return a.result==Bought && !commit(std::move(b))?Answer{NotNow}:a;
}
Answer Store::spend(int price){
    Book b=book;
    const auto a=b.spend(price);
    return a.result==Spent && !commit(std::move(b))?Answer{NotNow}:a;
}

std::string life(Flags& flags,uint64_t fresh){
    auto i=flags.lower_bound("life_");
    if(i!=flags.end() && i->compare(0,5,"life_")==0)return *i;
    return *flags.insert("life_"+std::to_string(fresh)).first;
}
void Payments::resume(Flags& flags,uint64_t fresh){
    current=life(flags,fresh);
    for(auto i=flags.lower_bound("due_");i!=flags.end() && i->compare(0,4,"due_")==0;++i){
        const auto pos=i->find('_',4);
        if(pos==std::string::npos || pos>10 || i->compare(pos+1,current.size()+1,current+"/"))continue;
        const int n=atoi(i->c_str()+4);
        if(n>0 && n<=100000)due[i->substr(pos+1)]=n;
    }
}
Result Payments::pay(Store& store,Flags& flags,const std::string& name,int amount){
    const std::string key=current+"/"+name;
    const auto r=store.earn(key,amount);
    if(r==Paid || r==Already){due.erase(key);flags.erase(owed(key,amount));}
    else {due[key]=amount;flags.insert(owed(key,amount));}
    return r;
}
int Payments::retry(Store& store,Flags& flags){
    int paid=0;
    for(auto it=due.begin();it!=due.end();){
        auto r=store.earn(it->first,it->second);
        if(r!=Paid && r!=Already)break;
        if(r==Paid)paid+=it->second;
        flags.erase(owed(it->first,it->second));
        it=due.erase(it);
    }
    return paid;
}
} }
