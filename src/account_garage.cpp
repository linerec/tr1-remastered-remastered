#include "account_garage.h"
#include "exchange.h"
#include "kept_file.h"

namespace trmod { namespace account {
namespace {
bool image(const veh::GarageData& g,Bytes& out){
    out.resize(8192);
    size_t n=0;
    if(!veh::garage_serialize_wire(g,out.data(),out.size(),&n))return false;
    out.resize(n);
    return true;
}
}
Garage& workshop(){static Garage g;return g;}
bool Garage::read(veh::GarageData& g){
    if(path.empty() || !veh::garage_load_file(path.c_str(),g,!overridePath.empty(),overridePath.c_str()))return false;
    legacy=g.pence;
    return true;
}
bool Garage::save(const veh::GarageData& g){
    return !kept::second() && !path.empty() && veh::garage_save_file(path.c_str(),g,!overridePath.empty(),overridePath.c_str());
}
bool migrate(Store& s,Garage& garage,const std::wstring& file,const std::wstring& coins){
    int seed=-1;
    if(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND){
        veh::GarageData g;
        if(garage.read(g)){
            exchange::Exchange x;
            Bytes data;
            int found=coins.empty()?0:kept::bytes(coins,data,sizeof x.s);
            if(found==1 && data.size()==sizeof x.s)memcpy(&x.s,data.data(),sizeof x.s);
            if(!found || (found==1 && data.size()==sizeof x.s && exchange::sound(x.s)))seed=g.pence+x.purse();
        }
    }
    return s.open(file,seed) && garage.repair(s);
}

// The first replacement is the commit: even if the second cannot be made today, both halves are on disk.
bool Garage::prepare(Store& s,const veh::GarageData& g,int change){
    if(g.read_only || !g.disk_tracked || !s.book.garage.empty() || s.locked || kept::second())return false;
    veh::GarageData check;
    if(!read(check) || check.disk_size!=g.disk_size || check.disk_checksum!=g.disk_checksum)return false;
    Book next=s.book;
    if(change<0 && (int64_t(change)+next.pence<0 || next.spend(-change).result!=Spent))return false;
    if(change>0 && next.earn("",change)!=Paid)return false;
    auto copy=g;
    copy.pence=legacy;
    if(!image(copy,next.garage))return false;
    next.before=g.disk_checksum;next.size=g.disk_size;
    return s.commit(std::move(next));
}
bool Garage::apply(Store& s,veh::GarageData& disk){
    const Book& b=s.book;
    if(b.garage.empty() || s.locked || kept::second())return false;
    Bytes present;
    if(disk.disk_existed && image(disk,present) && present==b.garage)return true;
    if(disk.disk_size!=b.size || disk.disk_checksum!=b.before)return false;
    veh::GarageData target;
    if(!veh::garage_deserialize_wire(b.garage.data(),b.garage.size(),target))return false;
    target.disk_tracked=true;target.disk_existed=disk.disk_existed;
    target.disk_size=b.size;target.disk_checksum=b.before;
    if(!save(target))return false;
    disk=target;
    return true;
}
bool Garage::finish(Store& s){
    Book next=s.book;
    next.garage.clear();next.size=next.before=0;
    return s.commit(std::move(next));
}
bool Garage::repair(Store& s){
    if(s.book.garage.empty())return true;
    veh::GarageData disk;
    return read(disk) && apply(s,disk) && finish(s);
}
bool Garage::write(Store& s,veh::GarageData& g,int change){
    if(!s.book.garage.empty() || g.read_only || kept::second())return false;
    if(!change){
        const int quoted=g.pence;
        g.pence=legacy;
        bool ok=save(g);
        g.pence=quoted;
        return ok;
    }
    if(!prepare(s,g,change))return false;
    // Keep the game's transient bay generations. Only the disk fingerprint changes.
    veh::GarageData disk;
    if(read(disk) && apply(s,disk)){
        g.disk_checksum=disk.disk_checksum;g.disk_size=disk.disk_size;g.disk_existed=true;
        finish(s);
    }
    return true;
}
} }
