// The guard's lamp belongs to the player, never to a slot. Control thread and menu.
#pragma once
#include <mutex>
#include <cstring>
#include "kept_file.h"

namespace trmod {
bool cfg_testing();
namespace lamp_kept {
enum Bit : uint32_t { Left=1, Taken=2 };
namespace detail {
struct Record {
    uint32_t magic=0x37344d4c, version=1, bits=0, check=0;
    uint32_t sum() const { return (magic ^ bits)*16777619u + version; }
};
struct Store {
    std::mutex lock;
    std::atomic<uint32_t> bits{0};
    std::atomic<bool> loaded{false}, dirty{false};
    bool locked=false;
    ULONGLONG retry=0;
    std::wstring path;

    void open(const std::wstring& name) {
        path=name;
        if(!path.empty()){
            std::vector<uint8_t> data;
            Record r;
            int was=0;
            auto found=kept::read(path,data,4096,[&](const std::vector<uint8_t>& v){
                if(v.size()<8)return kept::Broken;
                std::memcpy(&r,v.data(),(std::min)(v.size(),sizeof r));
                if(r.magic==Record{}.magic && r.version>1)return kept::Later;
                return v.size()==sizeof r && r.magic==Record{}.magic && r.version==1 &&
                    r.sum()==r.check ? kept::Whole : kept::Broken;
            },&was);
            locked=found==kept::NotOurs;
            if(found==kept::Good){bits=r.bits;dirty=was==1;}
        }
        loaded=true;
    }
    void save(){
        if(!dirty || locked || path.empty() || kept::second()){dirty=false;return;}
        Record r;
        r.bits=bits.load();
        r.check=r.sum();
        // Both transitions are permanent. Keep a complete spare even on first acquisition.
        dirty=!kept::write(path,&r,sizeof r) || !kept::write(path+L".old",&r,sizeof r,nullptr,0,false);
        retry=GetTickCount64()+2500;
    }
};
inline Store& store(){
    static Store s;
    if(!s.loaded){
        std::lock_guard<std::mutex> guard(s.lock);
        if(!s.loaded){
            std::wstring name;
            wchar_t root[MAX_PATH]={};
            const DWORD n=cfg_testing()?0:GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
            if(n && n<MAX_PATH-40){
                name=std::wstring(root)+L"\\TRR";
                if(CreateDirectoryW(name.c_str(),nullptr) || GetLastError()==ERROR_ALREADY_EXISTS)
                    name+=L"\\Kingsmere-lamp.bin";
                else name.clear();
            }
            s.open(name);
        }
    }
    return s;
}
inline void add(uint32_t bits){
    auto& s=store();
    std::lock_guard<std::mutex> guard(s.lock);
    const auto next=s.bits.load()|bits;
    if(next!=s.bits){s.bits=next;s.dirty=true;s.save();}
}
}
inline void tick(){
    auto& s=detail::store();
    if(!s.dirty)return;
    std::lock_guard<std::mutex> guard(s.lock);
    if(GetTickCount64()>=s.retry)s.save();
}
inline bool has(Bit bit=Taken){return (detail::store().bits.load() & bit)!=0;}
inline void give(Bit bit=Taken){detail::add(bit==Left?Left:Left|Taken);}
} }
