#include "../src/parlour_art.h"
#include <cassert>
#include <cstdio>
#include <sstream>

using namespace trmod::parlour;
static Work art;
static void check() {
    assert(art.count>0 && art.count<Work::limit && art.count%3==0);
    for(int i=0;i<art.count;++i) {
        const auto& v=art.v[i];
        assert(std::isfinite(dot(v.p,v.p)) && std::fabs(dot(v.n,v.n)-1)<.001f);
    }
    art.count=art.opaque=0;
}
static void counter() {
    for(int day : {0,58,59,178,333,334,364}) {
        Serving q;
        assert(q.order(day) && !q.order(day));
        assert(q.hot==(day<=58 || day>333));
        int eaten=0;
        for(int i=0;i<160;++i) eaten+=q.step(true);
        assert(eaten==1 && q.left==2);
        for(int i=0;i<2;++i) {
            q.taste();
            for(int j=0;j<36;++j) {
                art.snack(q); check();
                eaten+=q.step(false);
            }
        }
        assert(eaten==3 && !q.left && q.order(day));
    }
    std::istringstream in("sit");
    assert(test(in,[](int,int,int z,int room,double){ assert(room==253 && z==588299); }));
    assert(sitTest==60);
    puts("7 calendar edges, 21 portions, chair mark");
}
static void theatre() {
    Stage s;
    s.start();
    int ticks=0;
    auto key=[&](unsigned f,int n=1) {
        for(int i=0;i<n;++i) {
            ++ticks;
            s.step(controls(f,0,0,false));
            if (ticks%24==0 || s.rescue==50 || s.finished) {
                art.marble(); art.theatre(s,ticks/30.f); art.vapour({},ticks/30.f); check();
            }
            for(auto& l:s.line) {
                assert(l.pull>=0 && l.pull<=1 && l.tension>=0);
                assert(l.height>=0 && l.height<=Stage::travel && std::isfinite(l.swing));
            }
        }
    };
    auto select=[&](int i) {
        key(0);
        for(int n=0;n<3 && s.chosen!=i;++n) { key(i>s.chosen?8:4); key(0); }
        assert(s.chosen==i);
    };
    auto pull=[&](int i,int n=86,bool pay=false) { select(i); key(pay?65:64,n); key(0,7); };
    auto interrupt=[&]() {
        auto before=s;
        s.step(controls(0,0,0,true));
        key(8|64,60);
        assert(!s.active && before.act==s.act && before.hand==s.hand && before.turn==s.turn);
        assert(before.basin==s.basin && before.cherry==s.cherry && before.rescue==s.rescue);
        for(int i=0;i<3;++i) assert(before.line[i].pull==s.line[i].pull);
        s.start(); key(0);
    };
    assert(controls(0x2000000,91,0,false).pull && controls(0,-99,0,false).side==-1);
    short axes[]={60,15,23,-14};
    playing=true;
    assert(poll(0x40|8|0x80,axes)==0x80 && pad.x==60 && axes[0]==0 && axes[2]==23 && axes[3]==-14);
    playing=false;
    pull(0); assert(s.rescue && s.knocks==1); interrupt(); key(0,60);
    pull(1); pull(0); pull(2);
    assert(s.act==1 && s.mistake==2);
    pull(2,39,true); assert(s.act==2);
    pull(0); assert(!s.trap);
    pull(2); assert(!s.latched);
    pull(1); interrupt();
    pull(2); assert(s.latched);
    pull(1,34,true); assert(s.rise(1)>.9f);
    pull(0); assert(s.trap);
    pull(1,88,true); assert(s.act==3);
    pull(0); assert(s.cherry==0 && !s.linked);
    pull(2); key(0,86); assert(s.wet>.95f);
    pull(1); key(0,42); assert(s.rise(1)<.01f);
    interrupt();
    select(1); key(64,84); key(64|4); key(64,64);
    assert(s.linked && s.cherry>0);
    key(0,80); assert(s.cherry==0);
    select(1); key(64,86); key(64|4); key(64,155);
    assert(s.act==4);
    interrupt(); key(0,56); assert(s.finished && s.turn==1);
    printf("three acts, %d ticks, %d mistakes, full turn\n",ticks,s.knocks);
}
static void gramophone() {
    struct Bank {
        struct Group { unsigned first=3,count=1; } group;
        struct Clip { unsigned rate=48000,frames=2868001; } take;
        int find(const std::string& s) const { assert(s=="bassi_voice"); return 0; }
        const Group* groups() const { return &group; }
        const Clip& clip(int i) const { assert(i==3); return take; }
    } bank;
    int starts=0;
    auto begin=[&](){ ++starts; return true; };
    measure<Bank>(nullptr);
    play(); play();
    record.step(true,begin);
    assert(!starts && !record.disc.spinning() && record.pending);
    measure(&bank);
    assert(duration==1793);
    record.step(false,begin);
    assert(!starts && record.pending);
    record.step(true,[](){ return false; });
    assert(record.pending && !record.disc.spinning());
    record.step(true,begin);
    assert(starts==1 && record.disc.spinning() && !record.pending);
    assert(Record::street(-3,0,21) && Record::street(4,.1f,34));
    assert(!Record::street(2,0,-3) && !Record::street(15,0,7));
    assert(!Record::street(0,3,18) && !Record::street(0,0,40));
    record.crowd.push_back(44);
    for(int i=0;i<1793;++i) {
        assert(record.disc.spinning() && record.hears(44) && !record.hears(42));
        assert(record.disc.across()>=0 && record.disc.across()<1);
        assert(record.disc.phase()>=0 && record.disc.phase()<1);
        if (i%83==0) {
            art.gramophone(record.disc); check();
            play();
        }
        record.step(true,begin);
    }
    assert(!record.disc.spinning() && !record.hears(44));
    record.step(true,begin);
    assert(starts==1);
    art.gramophone(record.disc); check();
    std::istringstream input("record");
    assert(test(input,[](int x,int,int,int,double){ assert(x==136609); }));
    record.step(true,begin);
    assert(record.disc.spinning() && starts==2);
    puts("record 2868001/48000, 1793 ticks, queued once, listeners released, explicit replay");
}
int main() {
    gramophone();
    theatre();
    counter();
}
