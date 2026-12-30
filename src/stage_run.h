#pragma once
#include "stage_rules.h"

namespace trmod::city::stage {
// Only indices into the compiled book are used during play. The file uses
// stable names instead, so repacking rooms or reordering rules is harmless.
struct Stats { unsigned ticks=0, secrets=0, shots=0, hits=0, packs=0, falls=0; };
struct Progress {
    uint32_t magic=0x37345453, version=1, count=0, check=0;
    Stats stats;
    unsigned found=0, held=0, gates=0;
    Spot checkpoint;
    char room[17]={};
    uint8_t charges=0, taught=0, guns=0;  // formerly zero padding in v1
};
struct Slot {
    uint64_t tag=0;
    float target=0, back=0;
    int left=0;
    uint32_t value=0;
};
struct Hooks {
    void (*drive)(const Row&,float,bool)=nullptr;
    float (*water)(const Row&)=nullptr;
    bool (*belt)(int supply)=nullptr;
    void (*effect)(const Action&,Spot)=nullptr;
    void (*bell)(bool secret,Spot)=nullptr;
    bool (*armed)()=nullptr;
};
struct Run {
    Book book;
    Hooks hooks;
    Progress p;
    std::vector<Slot> slots;
    int flags=0,rooms=0,rules=0;
    int here=-1, dark=0, table=0;
    bool lit=false,dirty=false,ready=false;
    Spot her;
    int16_t* health=nullptr;

    bool start(View text,std::string& why);
    bool valid(const void* bytes,size_t n) const;
    bool load(const void* bytes,size_t n);
    void save(Progress& head) const;
    bool flag(int i) const { return i>=0 && i<rooms-flags && slots[flags+i].value!=0; }
    bool is(View name) const { return flag(book.flag(name)); }
    void set(int i,bool on);
    bool has(int key) const;
    int section() const;
    bool running() const { return ready && here>=0 && !flag(Done); }
    bool visible(int i) const;
    bool spendSignal();
    bool safeRoom() const { return here<0 || book.rooms[here].section==6; }
    const Rule* choice(int i) const;
    bool use(int i);
    bool give(int key,Spot at);
    void gate(int n,Spot at);
    void open(int n);               // as if she had set gate n: all that hangs on it, nothing of what lies ahead
    void again();                   // nothing has been done yet
    void signal();
    void finish();
    void step(int room,Spot feet,bool raised);
    void damage(int amount);
    bool recover();
    void restore(int area=0);
    bool lamps() const { return here<0 || slots[rooms+here].target!=0; }
    int checkpoint() const { return book.room(p.room); }
    void mark(int room,Spot at);
    void counts(int hits);
private:
    bool passes(const Rule& r) const;
    void fire(const Rule& r,Spot at);
    void drive(int i,float target,int ticks);
    void events(Trigger on,int id=-1);
};
Run& current();
}
