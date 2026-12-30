// See city_dialogue.h.
#include "city_dialogue.h"

#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace trmod { namespace dialogue {
bool take(const Live& from, Live& to) {
    std::memcpy(&to, &from, sizeof to);
    if (to.magic != kMagic || to.state > Failed || to.next > thought::Along || to.settled > 2) { to = {}; return false; }
    if (to.beats > uint32_t(kBeats)) to.beats = kBeats;
    if (to.rows > uint32_t(kRows)) to.rows = kRows;
    for(auto& w:to.will) {w.name[23]=0;w.to[47]=0;if(w.beat>kBeats)w.beat=kBeats;}
    for (auto& l : to.line) l[191] = 0;
    for (auto& r : to.row) r[79] = 0;
    return true;
}
// As for Word, the caller holds the shared channel lock.
bool exchange_scene(const Scene& s,Answered& a) {
    HANDLE h=OpenFileMappingW(FILE_MAP_WRITE,FALSE,L"Local\\TRR.Home.World.v9.talk");
    if(!h)return false;
    auto b=static_cast<Block*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(Block)));
    if(b){
        b->scene=s;
        a=b->answered;
        UnmapViewOfFile(b);
    }
    CloseHandle(h);
    if(!b || a.magic!=kMagic || a.serial!=s.serial || a.state!=Whole)return false;
    for(auto& d:a.cast){d.will.name[23]=0;d.will.to[47]=0;d.line[95]=0;}
    return true;
}
bool exchange(const Word& word, Live& live) {
    const HANDLE h = OpenFileMappingW(FILE_MAP_WRITE, FALSE, L"Local\\TRR.Home.World.v9.talk");
    bool there = false;
    if (h) {
        if (Block* b = static_cast<Block*>(MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(Block)))) {
            b->word = word;
            b->word.magic = kMagic;
            there = take(b->live, live);
            UnmapViewOfFile(b);
        }
        CloseHandle(h);
    }
    if (!there) live = {};
    return there;
}
} }
