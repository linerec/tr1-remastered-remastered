// The lifeboat's gear belongs to the player, never to a slot. Control thread and menu.
#pragma once
#include <mutex>
#include <cstring>
#include "kept_file.h"

namespace trmod {
bool cfg_testing();
namespace hook_kept {
enum Bit : uint32_t {
    Thrower=1, Rope=2, Winch=4, Felt=8, Chalk=16, Tied=32,
    HomeOnly=64, LeftBehind=128, Fired=256, Rang=512, Thanks=1024
};
namespace detail {
struct Record {
    uint32_t magic=0x31314d4b, version=1, bits=0, check=0;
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
        dirty=!kept::write(path,&r,sizeof r);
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
                    name+=L"\\Kingsmere-hook.bin";
                else name.clear();
            }
            s.open(name);
        }
    }
    return s;
}
inline void change(uint32_t add,uint32_t remove){
    auto& s=store();
    std::lock_guard<std::mutex> guard(s.lock);
    const auto next=(s.bits.load() | add)&~remove;
    if(next!=s.bits){s.bits=next;s.dirty=true;s.save();}
}
}
inline void tick(){
    auto& s=detail::store();
    if(!s.dirty)return;
    std::lock_guard<std::mutex> guard(s.lock);
    if(GetTickCount64()>=s.retry)s.save();
}
inline bool has(Bit bit=Thrower){return (detail::store().bits.load() & bit)!=0;}
inline void give(Bit bit=Thrower){detail::change(bit,0);}
inline bool everywhere(){return !has(HomeOnly);}
inline bool carry(){return !has(LeftBehind);}
inline void everywhere(bool on){detail::change(on?0u:HomeOnly,on?HomeOnly:0u);}
inline void carry(bool on){detail::change(on?0u:LeftBehind,on?LeftBehind:0u);}
inline bool allowed(bool home_or_city){return has() && carry() && (home_or_city || everywhere());}
inline float metres(){return has(Rope)?30.f:22.f;}
inline bool rope(){return has(Rope);}
inline bool winch(){return has(Winch);}
inline bool felt(){return has(Felt);}
inline bool chalk(){return has(Chalk);}
inline bool tied(){return has(Tied);}
} }
