#pragma once
#include "city_closed.h"
#include "kept_file.h"
#include <cstring>

namespace trmod { namespace city { namespace closed {
// Owned by the room controller under its lock. A test may give it a private path.
struct Store {
    std::wstring path;
    Progress written;
    bool dirty=false, locked=false;
    ULONGLONG retry=0;
    Progress open(const std::wstring& name) {
        *this=Store();
        path=name;
        if (path.empty()) return {};
        std::vector<uint8_t> data;
        Record r;
        int was=0;
        const auto found=kept::read(path,data,4096,[&](const std::vector<uint8_t>& bytes){
            if (bytes.size()<8) return kept::Broken;
            memcpy(&r,bytes.data(),(std::min)(sizeof r,bytes.size()));
            if (r.magic==Record{}.magic && r.version>1) return kept::Later;
            return bytes.size()==sizeof r && r.valid()?kept::Whole:kept::Broken;
        },&was);
        locked=found==kept::NotOurs;
        if (found==kept::Good) { written=r.p; dirty=was==1; }
        return written;
    }
    void update(Progress p) {
        if (locked || path.empty() || kept::second() || (!dirty && written==p)) return;
        if (dirty && GetTickCount64()<retry) return;
        const Record r(p);
        dirty=!kept::write(path,&r,sizeof r);
        if (dirty) retry=GetTickCount64()+2500;
        else written=p;
    }
};
} } }
