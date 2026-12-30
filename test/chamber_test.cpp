#include "../src/chamber_kept.h"
#include "../src/rig.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <set>

using namespace trmod;
using namespace trmod::chamber;

static void files(Book b) {
    wchar_t folder[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",folder,MAX_PATH);
    assert(n && n<MAX_PATH);
    const std::wstring path=std::wstring(folder)+L"\\LoweTest.bin";
    assert(path.find(L"chamber_test")!=std::wstring::npos);
    std::vector<uint8_t> bytes;
    b.check=b.sum();
    assert(kept::write(path,&b,sizeof b));
    assert(kept::read(path,bytes,4096,Book::inspect)==kept::Good);
    assert(!std::memcmp(&b,bytes.data(),sizeof b));
    bytes[12]^=1;
    assert(Book::inspect(bytes)==kept::Broken);
    assert(kept::write(path,bytes.data(),bytes.size()));
    int recovered=0;
    assert(kept::read(path,bytes,4096,Book::inspect,&recovered)==kept::Good && recovered==1);
    Book later=b;
    later.version++;
    assert(kept::write(path,&later,sizeof later));
    assert(kept::read(path,bytes,4096,Book::inspect)==kept::NotOurs);
}
static Book play(int hand,bool dummy=false) {
    rig::Book quest;
    std::set<std::string> flags={"rig_school"};
    auto sync=[&](bool reset=false){return quest.step(flags,reset,[](const char*){});};
    assert(sync(true)==rig::Sick);
    int answered=0;
    Book b;
    Run& r=b.run;
    r.dummy=dummy;
    int knocks=0, bangs=0, fog=0, answers=0, sleep=0, wrong=0, states=0;
    for (int t=0;t<18000 && r.phase!=Out;++t) {
        Input k;
        if (r.phase==Signal) {
            int taps=hand==2 && !wrong ? 2 : r.count();
            if (r.age>=12*r.count() && r.taps<taps && (!r.gap || r.gap<=20)) k.action=true;
        } else if (r.phase==Ask) {
            int pick=hand==1 && !r.said ? (r.lead()+1)%3 : r.lead();
            if (r.choice!=pick && !r.lastSide) k.side=1;
            if (r.choice==pick && r.age>=16) k.action=true;
        } else if (r.phase==Travel || r.phase==Ease) {
            float err=r.goal()-r.needle;
            float open=hand==0?.69f:hand==1?.62f:.54f;
            if (hand==2 && ((r.stop==0 && !bangs) || (r.stop && !fog))) open=1;
            if (hand!=2 || sleep || r.stop || t>440) {
                if (err>.16f) k.supply=open;
                if (err<-(r.stop==2?.001f:.16f)) k.vent=open;
            }
        }
        // Power off before every tick. A resumed run takes the same next step.
        b.check=b.sum();
        std::vector<uint8_t> data(sizeof b);
        std::memcpy(data.data(),&b,sizeof b);
        assert(Book::inspect(data)==kept::Whole);
        Book reloaded;
        std::memcpy(&reloaded,data.data(),sizeof b);
        states|=1<<r.phase;
        const Sound sound=r.step(k);
        assert(reloaded.run.step(k)==sound && !std::memcmp(&r,&reloaded.run,sizeof r));
        knocks+=sound==Inside; bangs+=sound==Bang; fog+=sound==Fog;
        answers+=sound==Answer; sleep+=sound==Drowsy; wrong+=sound==Repeat;
        if (sound==Answer && r.choice==r.lead()) {
            assert(r.detail==answered && r.depth==r.goal());
            rig::stop=++answered;
            assert(sync()==rig::Sick && flags.count(rig::k_stop[answered-1]));
            if (answered<4) assert(!flags.count(rig::k_stop[answered]));
        }
        assert(!flags.count("rig_up"));
        assert(r.valid());
    }
    std::printf("%s %d %.2f seconds, %d knocks, %d answers, %d faults\n",dummy?"drill":"Will",hand,r.ticks/30.,knocks,answers,r.faults);
    assert(r.phase==Out && r.depth==0 && knocks>=9);
    if (!dummy) {
        assert(answered==4);
        rig::happened(rig::Up);
        assert(!sync() && flags.count("rig_up"));
        assert(answers==(hand==1?8:4));
        if (hand==0) assert(!r.faults && r.ticks>=3600 && r.ticks<=5400);
        if (hand==2) assert(bangs && fog && sleep && wrong && states==31);
    }
    b.finish();
    return b;
}
int main() {
    auto good=play(0);
    auto average=play(1);
    auto clumsy=play(2);
    assert(good.run.ticks<average.run.ticks && good.run.ticks<clumsy.run.ticks);
    auto drill=play(0,true);
    assert(drill.drills==1 && drill.best==drill.last && drill.last>0 && !drill.run.ticks);
    drill.run.phase=Out; drill.run.ticks=drill.last+30; drill.finish();
    assert(drill.drills==2 && drill.last==drill.best+30);
    files(drill);
    // A visit from the list of places must never release story Will.
    rig::Book quest;
    std::set<std::string> flags;
    rig::call(rig::Sick);
    auto sync=[&]{return quest.step(flags,false,[](const char*){});};
    assert(sync()==rig::Sick);
    rig::happened(rig::Up);
    assert(sync()==rig::Sick && flags.empty());
    rig::call(0);
    assert(!sync() && flags.empty());
}
