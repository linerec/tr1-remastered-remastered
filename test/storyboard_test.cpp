#define NOMINMAX
#include <windows.h>
#include <cassert>
#include "../src/storyboard.h"

int main(){
    using namespace trmod::boards;
    Header h{};
    memcpy(h.magic,"TRSB0001",8);
    h.frames=5100; h.cuts=24; h.sheets=6; h.width=1672; h.height=941;
    assert(valid(h));
    h.sheets=65; assert(!valid(h));
    h.sheets=6; h.width=0; assert(!valid(h));
    Board b;
    b.h.cuts=2;b.cuts.resize(2);
    b.cuts[0].end=10;b.cuts[1].start=10;b.cuts[1].end=30;
    assert(cues(b.cuts,30,4) && b.index(9)==0 && b.index(10)==1);
    b.cuts[0].end=11;assert(!cues(b.cuts,30,4));
    b.cuts[0].end=10;b.cuts[1].panel=4;assert(!cues(b.cuts,30,4));
    b.cuts[1].panel=3;b.cuts[0].ko[95]=1;assert(!cues(b.cuts,30,4));
    std::vector<int16_t> data(30*perFrame*2,1000),out(4*perFrame);
    audio().start(data,false);
    audio().render(out.data(),2*perFrame,.5f);
    assert(out[0]==500 && audio().view().frame==2);
    audio().toggle();audio().render(out.data(),2*perFrame,1.f);
    assert(!out[0] && audio().view().paused && audio().view().frame==2);
    audio().seek(29,false);audio().render(out.data(),2*perFrame,1.f);
    assert(audio().view().ended && audio().view().frame==29 && out[0]==1000 && !out.back());
    audio().toggle();assert(!audio().view().paused && !audio().view().frame);
    audio().stop();out[0]=9;audio().render(out.data(),1,1.f);assert(out[0]==9);
    audio().start(data,true);audio().render(out.data(),perFrame,1.f);
    assert(audio().view().frame==1 && out[0]==0);
    audio().stop();
    puts("ALL PASS");
}
