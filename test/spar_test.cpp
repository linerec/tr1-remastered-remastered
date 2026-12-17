#include <cstdio>
#include "../src/encounter.h"
using namespace trmod;
using namespace trmod::spar;
static int failed;
void check(bool ok, const char* name) {
    if (!ok) ++failed;
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
}

int main() {
    Target left{12,830,-1.4f}, right{11,280,0.2f}, far{1,955,0}, behind{2,305,2.94f};
    check(left.inReach() && right.inReach() && !far.inReach() && !behind.inReach(), "selection cone and radius");
    check(!spar::relative({0,0,0,0},{0,220,300,0},7).inReach(), "floor separation");
    check(!left.touches(SlapLeft) && right.touches(SlapRight), "approach required before contact");
    Defence defence;
    defence.step(true,true);
    for(int i=0;i<5;i++)defence.step(true,true);
    check(!defence.parry(12,false) && defence.parry(12,true),"parry lasts six ticks, front only");
    check(!defence.answer(7) && defence.answer(12) && !defence.answer(12),"single response to the attacker");
    for(int i=0;i<33;i++)defence.step(true,true);
    check(!defence.parry(12,true),"holding walk cannot parry again");
    defence.step(true,false);defence.step(true,true);
    check(defence.parry(7,true),"guard rearms");
    for(int i=0;i<18;i++)defence.step(true,false);
    check(!defence.answer(7),"expired counter");
    defence.warn(5,11);defence.warn(8,13);
    check(defence.warning==5 && defence.span==11,"nearest threat first");
    Sequence q;
    q.step(false,true,far);
    check(q.move == Rest,"plain action outside range");
    q.step(false,true,left);
    check(q.move == WeaveLeft && q.locked == 12,"left approach and stable target");
    int count = 0;
    for (int i=0;i<50;++i) {
        if (q.step(false,false,right)) {
            check(q.move == SlapLeft && q.locked == 12,"unarmed tap");
            ++count;
            q.pause = 2;
        }
    }
    check(count == 1 && q.move == Rest,"held tap and hit stop produce one event");
    q.step(false,true,right);
    check(q.move == SlapRight,"other hand");
    auto strike = [&](Sequence& s, bool aim, bool press, Target target) {
        bool hit = s.step(aim,press,target);
        if (hit) s.confirm(true,aim);
        return hit;
    };
    auto firstHit = [&](Sequence& s) {
        s = {};
        s.start(Guard);
        strike(s,true,true,right);
        for (int i=0;i<6;++i) strike(s,true,false,right);
        check(s.move == Left && s.hits == 1 && s.beat == 0,"first contact starts timing");
    };
    auto link = [&](Sequence& s, int dt, Move next) {
        for (int i=1;i<=dt;++i) strike(s,true,i==dt,right);
        check(s.move == next && s.tick == 0 && s.holds(right.item),"combo continues on beat with target locked");
        for (int i=1;i<=contact[next];++i) strike(s,true,false,right);
    };
    firstHit(q);
    link(q,19,Right);
    link(q,21,Kick);
    check(!q.hits && q.pause==4,"steady three-hit finisher");
    firstHit(q);
    link(q,10,Right);
    link(q,6,Body);
    link(q,7,Left);
    link(q,10,Kick);
    check(!q.hits && q.pause==4,"quick five-hit finisher");
    firstHit(q);
    int more=0;
    for (int i=0;i<90;++i) if (strike(q,true,false,right)) ++more;
    check(!more && !q.hits && q.move==Guard,"holding attack cannot repeat");
    firstHit(q);
    strike(q,true,true,right);
    check(!q.hits && !q.holds(right.item),"early press breaks stun");
    firstHit(q);
    for (int i=0;i<15;++i) strike(q,true,i==14,right);
    check(!q.hits && q.move != Right,"gap between windows");
    firstHit(q);
    strike(q,true,false,left);
    check(!q.hits,"cannot transfer a combo");
    firstHit(q);
    for (int i=0;i<40;++i) strike(q,false,false,{});
    check(q.move == Rest && !q.hits,"releases");
    q.start(Guard);
    q.step(true,true,right);
    for (int i=0;i<6;++i) if (q.step(true,false,right)) q.confirm(false,true);
    check(!q.hits,"miss cannot start combo");
    encounter::Memory memory;
    const crowd::Profile bold{76,69,33}, cautious{27,21,50};
    crowd::Reaction witness;
    check(memory.hit(bold,1,false,false)==Angry && memory.hit(bold,3,false,false)==Rush &&
          memory.hit(cautious,2,false,false)==Flee &&
          witness.see(crowd::Scuffle,bold,26,6,0,0,false) && witness.response==crowd::Object &&
          witness.see(crowd::Noise,bold,26,6,0,0,false) && witness.response==crowd::Scatter,
          "witness, escalation and panic");
    street::Rig r{};
    r.n=15;
    for (int i=0;i<14;++i) r.joint[i]=uint8_t(i);
    // Use a topologically ordered head and spine.
    r.joint[13]=14;
    r.bones[13].parent=0;
    r.bones[14].parent=13;
    Reaction react;
    react.base.n=react.idle.n=15;
    react.age=3;
    street::Frame a,b;
    react.move=SlapLeft;
    react.pose(r,a);
    react.move=SlapRight;
    react.pose(r,b);
    check(street::decode(a.rot[14]).z.x * street::decode(b.rot[14]).z.x < 0,"opposite head turns");
    react.move=Body;
    react.pose(r,b);
    check(street::decode(a.rot[13]).z.y * street::decode(b.rot[13]).z.y < 0,"torso bends for body reaction");
    std::puts(failed ? "FAILED" : "ALL PASS");
    return failed ? 1 : 0;
}
