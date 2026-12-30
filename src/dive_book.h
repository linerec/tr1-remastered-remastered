#pragma once
#include "kept_file.h"
#include <cstring>

namespace trmod { namespace dive {
struct Book {
    uint32_t magic=0x31445652, tags=0, depth=0, ticks=0, sum=0;
    uint32_t check() const { return magic^(tags*33893u)^(depth*16777619u)^(ticks*31847u); }
    bool better(uint32_t dm,uint32_t time) {
        if (dm<50 || !time || dm<depth || (dm==depth && ticks<=time)) return false;
        depth=dm; ticks=time;
        return true;
    }
};
struct Logbook {
    Book book;
    std::wstring path;
    bool dirty=false, locked=false;
    bool load(const std::wstring& file) {
        path=file;
        std::vector<uint8_t> data;
        int was=0;
        auto got=kept::read(file,data,256,[](const std::vector<uint8_t>& bytes) {
            if (bytes.size()>sizeof(Book)) return kept::Later;
            if (bytes.size()!=sizeof(Book)) return kept::Broken;
            Book b;
            memcpy(&b,bytes.data(),sizeof b);
            if (b.magic!=Book{}.magic) return kept::Later;
            return b.tags<=511 && b.depth<=170 && b.sum==b.check() ? kept::Whole : kept::Broken;
        },&was);
        if (got==kept::Good) memcpy(&book,data.data(),sizeof book);
        locked=got==kept::NotOurs || was==2 || kept::second();
        dirty=was==1 && !locked;
        return !locked && !was;
    }
    bool save() {
        if (path.empty() || locked) return false;
        book.sum=book.check();
        dirty=!kept::write(path,&book,sizeof book);
        return !dirty;
    }
};
} }
