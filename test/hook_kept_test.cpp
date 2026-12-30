#define NOMINMAX
#include "../src/hook_kept.h"
#include <cstdio>
namespace trmod { bool cfg_testing(){return true;} }
using namespace trmod;
using namespace hook_kept;
#define CHECK(x) do { if(!(x)){std::printf("failed at %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(){
    const std::wstring base=L"hook_kept_test_"+std::to_wstring(GetCurrentProcessId());
    const auto path=base+L".bin";
    CHECK(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES);
    auto& s=detail::store();
    s.open(path);
    CHECK(!has() && !allowed(true) && carry() && everywhere() && metres()==22);
    give();
    CHECK(allowed(false));
    for(auto b:{Tied,Chalk,Felt,Winch,Rope}){give(b);give(b);}
    everywhere(false);
    CHECK(allowed(true) && !allowed(false));
    carry(false);
    detail::Store old;
    old.open(path);
    CHECK(old.bits==255 && !allowed(true) && metres()==30);
    CHECK(rope() && winch() && chalk() && felt() && tied());
    kept::second()=true;
    carry(true);
    detail::Store other;
    other.open(path);
    CHECK(other.bits==255);
    kept::second()=false;
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    CHECK(h!=INVALID_HANDLE_VALUE);
    detail::Store held;
    held.open(path);
    CHECK(held.locked);
    give(Fired);
    CHECK(s.dirty);
    CloseHandle(h);
    s.retry=0;
    tick();
    CHECK(!s.dirty);
    detail::Store retry;
    retry.open(path);
    CHECK(retry.bits==s.bits.load());
    give(Rang);
    CHECK(kept::write(path,"bad",3,nullptr,0,false));
    detail::Store rescued;
    rescued.open(path);
    CHECK(rescued.bits==retry.bits.load() && rescued.dirty);
    rescued.save();
    detail::Record future;
    future.version=2;
    CHECK(kept::write(path,&future,sizeof future));
    detail::Store later;
    later.open(path);
    CHECK(later.locked);
    for(auto end:{L"",L".old",L".broken"})DeleteFileW((path+end).c_str());
    puts("hook: defaults, both switches, five upgrades, restart, second game, sharing, retry, recovery, future version OK");
    return 0;
}
