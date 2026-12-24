// Private Home journal. Never open a passport slot or replace an old entry.
#pragma once
#include <algorithm>
#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "town_memory.h"

namespace trmod { namespace archive {
using Id=uint64_t;
constexpr Id create=1;
constexpr uint32_t format=0x31484d54;
struct Header {
    uint32_t magic=format, bytes=0;
    Id id=0;
    int32_t rooms=0,room=-1,x=0,y=0,z=0,yaw=0,hp=0,outfit=0;
    int32_t key=0,guns=0,smallKits=0,largeKits=0,watched=0,done=0;
    uint32_t minute=0,geometry=0,used=0;
    bool sane(Id expected)const{
        return magic==format && id==expected && id>create && rooms>0 && rooms<=1024 &&
            room>=0 && room<rooms && x>=-2000000 && x<=2000000 && z>=-2000000 && z<=2000000 &&
            y>=-32768 && y<=32767 && yaw>=-32768 && yaw<=32767 && hp>0 && hp<=1000 &&
            outfit>=0 && outfit<45 && key>=0 && key<=1 && guns>=0 && guns<=1 &&
            smallKits>=0 && smallKits<=255 && largeKits>=0 && largeKits<=255 && watched>=0 && watched<=1 &&
            done>=0 && done<=1000 && minute>=480 && minute<=20000000;
    }
};
using Names=std::set<std::string>;
struct Record {
    Header h;
    char ids[65536]{};
    neighbours::File town;
    uint32_t checksum=0;
    bool pack(const Names& flags,const Names& seen){
        h.used=0;
        for(auto group:{&flags,&seen}){
            for(const auto& id:*group){
                if(id.empty() || id.size()>255 || h.used+2+id.size()>sizeof(ids))return false;
                ids[h.used++]=char(id.size());
                memcpy(ids+h.used,id.data(),id.size());
                h.used+=uint32_t(id.size());
            }
            if(h.used==sizeof(ids))return false;
            ids[h.used++]=0;
        }
        return true;
    }
    void seal(){
        h.bytes=sizeof(Record);
        h.minute=town.world.minute;
        town.seal();
        checksum=neighbours::hash(this,offsetof(Record,checksum));
    }
    bool unpack(Id expected,Names& flags,Names& seen)const{
        if(!h.sane(expected) || h.bytes!=sizeof(Record) || h.used>sizeof(ids) ||
           checksum!=neighbours::hash(this,offsetof(Record,checksum)) ||
           h.minute!=town.world.minute || !town.valid())return false;
        Names a,b;
        size_t pos=0;
        for(auto group:{&a,&b})for(;;){
            if(pos>=h.used)return false;
            size_t len=uint8_t(ids[pos++]);
            if(!len)break;
            if(pos+len>h.used || memchr(ids+pos,0,len) || !group->emplace(ids+pos,len).second)return false;
            pos+=len;
        }
        if(pos!=h.used)return false;
        flags.swap(a);seen.swap(b);
        return true;
    }
};
static_assert(std::is_trivially_copyable<Record>::value,"archive holds values only");

inline std::wstring path(const std::wstring& dir,Id id){
    wchar_t s[32];
    swprintf_s(s,L"\\%016llX.trh",id);
    return dir+s;
}
inline bool read(const std::wstring& dir,Id id,void* dst,DWORD bytes){
    if(dir.empty() || id<=create)return false;
    HANDLE file=CreateFileW(path(dir,id).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    LARGE_INTEGER size{};
    bool ok=GetFileSizeEx(file,&size) && size.QuadPart==sizeof(Record) &&
            ReadFile(file,dst,bytes,&n,nullptr) && n==bytes;
    CloseHandle(file);
    return ok;
}
inline bool append(const std::wstring& dir,Record& r){
    if(dir.empty() || (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS))return false;
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    r.h.id=(Id(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
    for(int i=0;i<32;++i,++r.h.id){
        auto dest=path(dir,r.h.id),tmp=dest+L".part";
        if(GetFileAttributesW(dest.c_str())!=INVALID_FILE_ATTRIBUTES)continue;
        r.seal();
        Names a,b;
        if(!r.unpack(r.h.id,a,b))return false;
        HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE){
            if(GetLastError()==ERROR_FILE_EXISTS)continue;
            return false;
        }
        DWORD bytes=0;
        bool ok=WriteFile(f,&r,sizeof(r),&bytes,nullptr) && bytes==sizeof(r) && FlushFileBuffers(f);
        CloseHandle(f);
        if(ok && MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH))return true;
        DeleteFileW(tmp.c_str());
        return false;
    }
    return false;
}
inline std::vector<Header> list(const std::wstring& dir){
    std::vector<Header> result;
    if(dir.empty())return result;
    WIN32_FIND_DATAW fd{};
    HANDLE find=FindFirstFileW((dir+L"\\*.trh").c_str(),&fd);
    if(find==INVALID_HANDLE_VALUE)return result;
    do {
        wchar_t* end=nullptr;
        auto id=wcstoull(fd.cFileName,&end,16);
        if(end!=fd.cFileName+16 || _wcsicmp(end,L".trh"))continue;
        Header h;
        if(read(dir,id,&h,sizeof(h)) && h.sane(id) && h.bytes==sizeof(Record))result.push_back(h);
    }while(FindNextFileW(find,&fd));
    FindClose(find);
    std::sort(result.begin(),result.end(),[](const Header& a,const Header& b){return a.id>b.id;});
    return result;
}
// The overlay owns the selection. Only the simulation thread reads game state.
struct Channel {
    std::mutex lock;
    std::wstring directory;
    unsigned generation=0;
    Id command=0;
    void begin(const std::wstring& dir){
        std::lock_guard<std::mutex> hold(lock);
        ++generation;command=0;directory=dir;
    }
    bool post(unsigned session,Id id){
        std::lock_guard<std::mutex> hold(lock);
        if(session!=generation || directory.empty() || command || !id)return false;
        command=id;return true;
    }
    Id take(){
        std::lock_guard<std::mutex> hold(lock);
        Id id=command;command=0;return id;
    }
};
inline Channel& channel(){static Channel c;return c;}
} }
