#include "../src/residents.h"
#include "../src/town_day.h"
#include "../src/home_daylight.h"
#include "../src/home_weather.h"
#include "../src/town_memory.h"
#include <cstdio>
using namespace trmod::residents;
int main() {
    int failures=0;
    auto test = [&](bool ok,const char* name) {
        if (!ok) { std::printf("FAIL %s\n",name); ++failures; }
    };
    {
        using trmod::daylight::advance;
        using trmod::daylight::sample;
        test(advance(0,"08:00")==0 && advance(0,"07:59")==1439 &&
             advance(90*959,"00:01")==2, "forward clock around midnight");
        test(advance(0,"24:00")<0 && advance(0,"07:60")<0 && advance(0,"")<0 &&
             advance(0,"14:0a")<0 && advance(0,"14:000")<0, "bad test time");
        for (int minute=0; minute<1440; ++minute) {
            const auto now=sample(90*minute);
            const auto next=sample(90*(minute+1440));
            test(now.hour==next.hour && now.night==next.night && now.lamps==next.lamps, "daily light cycle");
            if (now.hour>=8 && now.hour<=17)
                test(now.night==0 && now.lamps==0 && now.amber==0, "unchanged daylight");
            if (now.hour>=21 || now.hour<4.5f)
                test(now.night==1 && now.lamps==1 && now.amber==0, "full night");
        }
        test(sample(11*60*90).amber>.95f && sample(11*60*90+1).night>sample(11*60*90).night,
             "continuous dusk between clock minutes");
    }
    {
        using namespace trmod::weather;
        const auto start=sample(0), shower=sample(45*90), after=sample(85*90), clear=sample(155*90);
        test(start.rate==0 && shower.rate>.5f && shower.wet==1 &&
             after.rate==0 && after.wet>.75f && clear.wet==0,"rain, accumulation, drainage");
        for(int m=1;m<1440*12;++m) {
            const auto a=sample(m*90-1),b=sample(m*90);
            test(b.rate>=0 && b.rate<=1 && b.wet>=0 && b.wet<=1 &&
                 std::fabs(a.rate-b.rate)<.01f && std::fabs(a.wet-b.wet)<.01f, "continuous weather");
        }
        test(sample(0,Mode::Shower).wet==1 && sample(45*90,Mode::Clear).wet==0 &&
             sample(0,Mode::Wet).rate==0, "weather overrides");
        Track t;
        const auto c=t.update(137,0,2560,0,0);
        test(c.dx==0 && c.dz==1 && c.length==940 && c.halfTrack==293 && c.y==2252,"cab lights");
        t.update(137,0,2560,64,0);
        test(t.update(137,0,2560,75,0).brake==1,"braking lamps");
        const auto bus=t.update(138,4096,2560,75,1.5707963f);
        test(bus.dx>.999f && bus.length==1384 && bus.halfTrack==397 && bus.brake==0,"bus turn and reset");
    }
    Header h{magic,11,60,7,300,0,{}};
    test(fresh(h,61) && !fresh(h,2700),"heartbeat timeout");
    h.heartbeat=0xfffffff0;
    test(fresh(h,6),"clock wrap");
    h.owner=0;
    test(!fresh(h,6),"explicit shutdown");
    Plan p{"porter",25,7,3,Stroll,Calm,88,84,16,40,82,1,0,0,0,0,0,"Geoffrey","Morning."};
    auto accepts_here = [&]() { return accepts(p,7,"porter",25,3); };
    test(accepts_here(),"known actor");
    test(!accepts(p,8,"porter",25,3) && !accepts(p,7,"porter",25,4) &&
         !accepts(p,7,"clerk",25,3) && !accepts(p,7,"porter",27,3),"stale world, event or actor");
    test(pace(p,24)==18 && reaction(p,false,2)==Confront && reaction(p,true,2)==Watch,"profile");
    p.mood=Scared;
    test(reaction(p,false,2)==Leave,"panic");
    p.activity=Hurry;
    test(pace(p,25)==30,"brisk route");
    p.energy=7;
    test(pace(p,25)==19,"fatigue over hurry");
    p.activity=99;
    test(!accepts_here(),"action outside allowlist");
    p.activity=Routine;
    p.action=65;
    test(!accepts_here(),"invalid action index");
    p.action=0;
    p.trust=101;
    test(!accepts_here(),"invalid relationship");
    p.trust=18;
    p.line[0]='\n';
    test(!accepts_here(),"control character");
    std::memset(p.line,'X',sizeof(p.line));
    test(!accepts_here(),"missing terminator");
    for(int id=20;id<=239;++id){
        int seen=0;
        for(int t=0;t<1440*90;t+=90){
            auto s=trmod::town::schedule(t,id,1<<(id%7));
            test(s.minute==480+t/90 && s.until>s.minute && s.until<=s.minute+400,"continuous daily schedule");
            seen|=1<<s.duty;
            for(int target=0;target<4;++target){
                const int stop=trmod::town::stop(s.duty,target,id);
                test(stop>=0 && stop<=100 && (stop>50)==bool(target%2),"pedestrian uses one side at a time");
            }
        }
        test((seen&(seen-1))!=0,"change of activity during the day");
    }
    Memory memory;
    test(sees(900,800,true) && !sees(900,-800,true) && !sees(900,800,false) &&
         !sees(4300,4000,true),"distinguish line of sight, bearing and distance");
    test(memory.remember(480,false,"lara") && memory.events[0].actor[0]==0,"earshot gives no name");
    test(memory.remember(480,true,"lara") && !memory.remember(480,false,"lara") &&
         memory.events[0].sense==Saw && !strcmp(memory.events[0].actor,"lara"),"keep the sighting");
    for(unsigned t=481;t<486;t++)memory.remember(t,false,nullptr);
    test(memory.events[0].minute==485 && memory.events[3].minute==482,"bounded personal history");
    {
        using namespace trmod::neighbours;
        Policy policy;
        Policy low={-1,-1,-1,-1,-1},high={800,800,800,800,800};
        low.limit();high.limit();
        test(low.days==1 && low.radius==3 && high.days==90 && high.radius==16,"options clamped");
        for(auto settings:{low,high,policy})for(int i=2;i<242;++i){
            auto own=settings.personal(i);
            test(own.threshold<=int(detail) && own.threshold>own.batch && own.batch>=1,"valid individual capacity");
        }
        static File saved;
        auto& w=saved.world;
        auto& a=*w.bind(21);auto& b=*w.bind(22);auto& c=*w.bind(23);auto& d=*w.bind(24);
        test(w.bind(21)==&a && !w.bind(0) && !w.bind(player),"stable resident key");
        test(a.observe(500,true,player,policy) && b.observe(500,false,player,policy),"different views");
        test(!a.observe(500,false,0,policy) && !b.recent[0].subject,"never infer a name from sound");
        auto report=a.tell(b,501);
        test(report!=nullptr,"hearer may learn a name");
        if(report)b.receive(*report,a.owner,501,policy);
        auto hearsay=[](const Note& n){return n.kind==Report;};
        auto heard=[](const Note& n){return n.kind==Sound;};
        test(b.newest(heard) && b.newest(hearsay) && !a.tell(b,502) && !b.tell(a,502),"no echo or overwriting");
        auto relay=b.tell(c,503);
        // If the account includes a name, carry it as a report even when the speaker also heard it.
        if(relay)c.receive(*relay,b.owner,503,policy);
        auto n=c.newest(hearsay);
        test(n && n->origin==a.owner && n->teller==b.owner && n->subject==player &&
             n->hops==2 && !c.tell(d,504),"original and immediate sources, two hop limit");
        b.wake(700,policy);
        test(b.size()==1 && b.newest(heard) && b.newest(hearsay) && b.newest(hearsay)->teller==a.owner,
             "compaction keeps perception and provenance separate");
        test(book(a,b,700,709,300,150,policy) && !book(a,c,700,711,150,300,policy),"no double booking");
        test(!mutual(a,b,708) && mutual(a,b,709) && !mutual(a,b,718),"appointment window");
        a.date.waited=716;
        a.wake(718,policy);b.wake(718,policy);
        test(a.find(b.owner) && a.find(b.owner)->score<0 && b.recent[0].kind==Lapsed &&
             !b.find(a.owner) && !a.date.peer && !b.date.peer,"no blame without waiting");
        test(book(c,d,718,727,0,0,policy),"book a second pair");
        c.wake(3000,policy);
        test(!c.date.peer && !c.find(d.owner) && !c.newest([](const Note& x){return x.kind==Lapsed;}),
             "catch-up does not simulate unseen events");
        w.minute=3000;saved.seal();
        test(saved.valid() && sizeof(File)<524288,"bounded checked persistence");
        static File restored;
        std::memcpy(&restored,&saved,sizeof(File));
        test(restored.valid() && restored.world.bind(22)->newest(hearsay)->teller==21,"file round trip");
        restored.world.books[0].owner=999;
        test(!restored.valid(),"corrupt data");
        restored=saved;
        ++restored.magic;
        test(!restored.valid(),"different format");
        b.wake(500+day*policy.days,policy);
        test(!b.newest(hearsay) && !b.newest(heard),"retention applies to archive");
        Book visitor;visitor.owner=110;
        visitor.add({480,player,0,0,Hurt},480,policy);
        visitor.add({481,player,0,0,Forgiven},481,policy);
        visitor.add({482,player,0,0,Spoke},482,policy);
        visitor.wake(800,policy);
        test(visitor.personal() && visitor.personal()->kind==Forgiven,"an apology survives ordinary chatter");
        static LegacyFile old{};
        old.magic=0x314d4257;old.minute=3000;old.days=14;old.hours=2;old.batch=8;old.threshold=24;old.radius=7;
        old.old[0].owner=b.owner;
        old.old[0].updated=2800;
        old.old[0].archive[0]={2500,player,0,22,Sight};
        old.checksum=hash(reinterpret_cast<const uint8_t*>(&old)+8,sizeof(old)-8);
        test(restored.upgrade(old) && restored.world.books[0].owner==22 &&
             restored.world.books[0].newest([](const Note& e){return e.kind==Sight;})->subject==player,
             "migrate a checked v1 resident with an old summary");
        old.old[0].owner=999;
        test(!restored.upgrade(old),"reject damaged v1 file");
        static PreviousFile previous{};
        previous.magic=0x324d4257;previous.minute=1200;
        previous.settings=policy;
        auto& v2=previous.old[0];
        v2.owner=801;v2.archive[2]={910,player,802,803,Report,2};
        v2.recent[0]={980,0,0,801,Sound};
        v2.faint[1]={490,0,0,Spoke};v2.lastMerge=1000;
        v2.bonds[0]={802,1100,48,3};
        previous.checksum=hash(reinterpret_cast<const uint8_t*>(&previous)+8,sizeof(previous)-8);
        test(restored.upgrade(previous),"v2 checksum and conversion");
        auto& grown=restored.world.books[0];
        test(grown.faded(Spoke) && grown.lastMerge==1000 && grown.find(802) &&
             grown.newest(hearsay) && grown.newest(hearsay)->origin==803 &&
             grown.newest(heard) && !grown.newest(heard)->reviews,"v2 traces, bonds and sources survive");
        previous.old[0].owner=999;
        test(!restored.upgrade(previous),"reject damaged v2");
        test(grown.recall(Sound,980,1200,policy),"review converted memory");
        restored.seal();test(restored.valid(),"v3 reviews survive checksumming");
        grown.recent[0].reviews=4;restored.seal();test(!restored.valid(),"reject unbounded rehearsal");

        Book careful,casual;
        careful.owner=31;casual.owner=32;
        careful.interests={Focus::Danger,35,20,50};
        casual.interests={Focus::People,70,20,82};
        for(auto who:{&careful,&casual}){
            who->observe(480,false,0,policy);
            who->add({500,player,0,0,Spoke},500,policy);
            who->wake(500+day,policy);
        }
        test(careful.faded(Spoke) && casual.personal(),"sociable person remembers conversations longer");
        careful.wake(480+8*day,policy);casual.wake(480+8*day,policy);
        test(careful.newest(heard) && casual.faded(Sound),"personal danger salience changes detail horizon");
        test(!casual.recall(Sound,480,480+8*day,policy),"no recall after fading");
        Book repeated;repeated.owner=43;
        repeated.observe(500,true,player,policy);
        repeated.observe(501,true,player,policy);
        repeated.observe(502,true,64,policy);
        test(!repeated.recent[0].repeats && !repeated.recent[1].repeats,"different actors and brief bursts do not count");
        repeated.observe(520,true,player,policy);
        repeated.observe(560,true,player,policy);
        test(repeated.recent[0].repeats==2 && repeated.recent[1].repeats==2,"separated experiences build familiarity");
        repeated.wake(560+8*day,policy);
        auto latest=repeated.newest([](const Note& e){return e.kind==Sight;});
        test(latest && latest->when==560 && latest->subject==player,"repeated sight lasts through day eight");
        repeated.wake(560+9*day,policy);
        test(!repeated.newest([](const Note& e){return e.kind==Sight;}),"repetitions eventually fade");

        Book teller,listener,outsider;teller.owner=50;listener.owner=51;outsider.owner=52;
        teller.observe(490,true,player,policy);
        test(teller.recall(Sight,490,510,policy) && !teller.recall(Sight,490,590,policy),"discussion throttle");
        listener.receive(teller.recent[0],50,510,policy);
        test(listener.recent[0].reviews==0 && listener.recent[0].repeats==0,"no inherited memory strength");
        listener.wake(800,policy);
        test(listener.revisit(teller,800,policy) && !listener.revisit(outsider,800,policy) &&
             !listener.tell(outsider,800),"two people revisit an old report in private");
        for(unsigned at:{800,900,1000})test(listener.recall(Report,490,at,policy),"spaced recall on archived report");
        test(!listener.recall(Report,490,1200,policy),"bounded discussion bonus");
        listener.wake(490+3*day,policy);
        auto retained=listener.newest(hearsay);
        test(retained && retained->when==490 && retained->teller==50 && retained->origin==50 &&
             retained->reviews==3 && !listener.newest(heard),"reinforced hearsay stays hearsay");
        auto shorter=policy;shorter.days=3;shorter.limit();
        listener.wake(490+3*day,shorter);
        test(!listener.newest(hearsay) && !listener.fadedMask(),"final cutoff overrides bonus");

        Book layers;layers.owner=72;
        layers.add({480,25,0,0,Conversation},480,policy);
        layers.add({480,player,0,0,Spoke},480,policy);
        layers.add({480,0,0,72,Sound},480,policy);
        layers.add({480,player,41,39,Report,2},480,policy);
        layers.wake(600,policy);
        test(layers.size()==1 && layers.recent[0].kind==Sound && layers.newest(hearsay),
             "routine notes summarise independently of salient ones");
        layers.wake(480+day,policy);
        test(!layers.size() && layers.newest(heard) && !layers.newest(hearsay) &&
             layers.faded(Report) && layers.faded(Report)->teller==41 && layers.faded(Report)->origin==39 &&
             layers.faded(Spoke) && !layers.faded(Conversation),"day one fades source and contact, drops small talk");
        layers.wake(480+day*7,policy);
        test(!layers.newest(heard) && layers.faded(Sound) && !layers.faded(Sight) &&
             !layers.tell(d,480+day*7),"week-old sound loses details, cannot spread");
        layers.wake(480+day*14,policy);
        test(!layers.fadedMask(),"faint traces expire from original event time");
        Book pressure;pressure.owner=73;
        pressure.observe(480,true,player,policy);
        for(unsigned k=0;k<140;++k)pressure.add({481+k,k+100,0,0,Conversation},481+k,policy);
        test(pressure.newest([](const Note& e){return e.kind==Sight;})!=nullptr,"reserve important summaries");
        Policy changed=policy;changed.dailyDays=2;changed.vividDays=4;changed.vividHours=5;changed.hazeHours=3;
        changed.limit();pressure.wake(480+day*4,changed);
        test(pressure.faded(Sight)!=nullptr,"editable layer horizon");
        pressure.wake(480+day*5,policy);
        test(!pressure.newest([](const Note& e){return e.kind==Sight;}),"raising the limit never recreates lost detail");
        Book busy;busy.owner=148;
        Policy own=policy.personal(busy.owner);
        for(int i=0;i<own.threshold;++i)busy.add({800u+unsigned(i),25,0,0,Conversation},850,policy);
        test(busy.size()==own.threshold-own.batch,"compress requested batch");
        for(uint32_t t=900;t<30000;++t)busy.add({t,25,0,0,Conversation},t,policy);
        busy.wake(31000,policy);
        auto grouped=busy.newest([](const Note& x){return x.kind==Conversation;});
        test(!busy.size() && grouped && grouped->count>20000 && grouped->when==29999,"long running compression");
        for(unsigned i=25;i<70;++i)busy.bond(i).change(150,31000+i);
        test(!busy.find(25) && busy.find(69) && busy.find(69)->score==100,"bounded relationships");
        busy.wake(31069+day*100,policy);
        test(!busy.latest() && !busy.newest([](const Note&){return true;}),"dormant resident forgets");
    }
    if (!failures) std::puts("ALL PASS");
    return failures ? 1 : 0;
}
