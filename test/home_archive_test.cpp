#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include "../src/home_archive.h"

int main(){
    using namespace trmod::archive;
    static Record a,b;
    auto& h=a.h;
    h.room=204;h.rooms=253;h.hp=812;h.guns=1;h.key=1;h.watched=1;
    a.town.world.minute=1337;
    auto book=a.town.world.bind(324);
    assert(book);book->updated=100;
    Names flags{"called","dressed","gate_open"},seen{"natla_call","work"},f,s;
    assert(a.pack(flags,seen));
    wchar_t root[MAX_PATH]{},file[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH,root) && GetTempFileNameW(root,L"trh",0,file));
    assert(DeleteFileW(file));
    std::wstring dir=file;
    assert(append(dir,a));
    auto first=h.id;
    h.hp=430;
    assert(append(dir,a) && h.id!=first);
    auto entries=list(dir);
    assert(entries.size()==2 && entries[0].id==h.id);
    assert(read(dir,first,&b,sizeof(b)) && b.unpack(first,f,s));
    assert(b.h.hp==812 && b.h.guns==1 && b.h.key && b.h.watched);
    assert(f==flags && s==seen && b.town.world.bind(324)->updated==100 && b.h.minute==1337);
    assert(!b.unpack(h.id,f,s));
    b.h.hp=345;
    assert(!b.unpack(first,f,s));
    b.h.room=b.h.rooms;b.seal();
    assert(!b.unpack(first,f,s));
    b.h.room=1;b.h.used=1;b.seal();
    assert(!b.unpack(first,f,s) && f==flags && s==seen);
    assert(!b.pack({std::string(256,'a')},seen));
    HANDLE broken=CreateFileW(path(dir,first).c_str(),GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,0,nullptr);
    assert(broken!=INVALID_HANDLE_VALUE);CloseHandle(broken);
    assert(!read(dir,first,&b,sizeof(b)) && list(dir).size()==1);
    // As many errands as the town will ever have may be done, and she may wear any of the game's 45 outfits: the save is
    // not refused for it.
    const auto second=h.id;
    h.done=5;h.outfit=15;
    assert(append(dir,a) && a.unpack(h.id,f,s));
    assert(DeleteFileW(path(dir,h.id).c_str()));
    h.done=h.outfit=0;
    h.id=second;
    Channel c;
    c.begin(dir);
    assert(c.post(c.generation,first) && !c.post(c.generation,create));
    c.begin(dir);
    assert(!c.take() && !c.post(c.generation-1,first));
    assert(c.post(c.generation,create) && c.take()==create && !c.take());
    assert(DeleteFileW(path(dir,h.id).c_str()) && DeleteFileW(path(dir,first).c_str()) && RemoveDirectoryW(file));
    puts("RESULT: ALL PASS");
}
