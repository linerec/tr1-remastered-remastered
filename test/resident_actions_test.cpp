#include "../src/resident_actions.h"
#include <cstdio>
#include <set>
#include <string>
using namespace trmod::daily;

int main() {
    int failed=0;
    auto check=[&](bool ok,const char* label) {
        if(!ok){std::printf("FAIL %s\n",label);++failed;}
    };
    std::set<std::string> names;
    check(!bit(0) && !bit(65) && !find(0),"idle and out of range are never offers");
    for(const auto& script:library) {
        check(names.insert(script.name).second,"unique action");
        check(find(script.id)==&script,"stable id");
        for(int hands=0;hands<=2;++hands) {
            for(int j=-1;j<=2;++j) {
                for(bool meet:{false,true})for(bool wary:{false,true}) {
                    Options scene{hands,j,meet,wary};
                    bool possible=(scene.mask()&bit(script.id))!=0;
                    bool allowed=hands>=script.hands && (wary ? script.context==Tense :
                      script.context==Solo || (script.context==Meet && meet) ||
                      (script.context==Pair && j>=script.hands && !meet));
                    check(possible==allowed,"must have hands and an eligible partner");
                }
            }
        }
        for(int tick=0;tick<script.length();++tick) {
            int a=tick,b=tick;
            auto left=script.sample(a,false), right=script.sample(b,true);
            check(left && a>=0 && a<left->ticks,"lead phase");
            check(script.context==Pair ? right && a==b && left->ticks==right->ticks : !right,
                  "partners share every transition");
        }
        int end=script.length();
        check(!script.sample(end,false),"bounded playback");
    }
    check(freeChain(20)==-1 && freeChain(16)==10 && freeChain(185)==7 && freeChain(34)==0,
          "prop rules match the model's shoulder chains");
    int siteTypes=0;
    for(const auto& action:library)if(action.context>=Seat){
        Options o{2,-1,false,false,bit(action.id)};
        check((o.mask()&bit(action.id))!=0,"matching site enables its action");
        for(const auto& other:library)if(other.context>=Seat && other.id!=action.id)
            check(!(o.mask()&bit(other.id)),"no cross-site permission");
        o.meeting=true;
        check(!(o.mask()&bit(action.id)),"nearby visitor takes priority");
        o.meeting=false;o.tense=true;
        check(!(o.mask()&bit(action.id)),"tension takes priority");
        siteTypes|=1<<int(action.context);
    }
    check(siteTypes!=0,"site has action");
    Routine actor;
    actor.begin(33,125);actor.site=0;actor.approaching=true;actor.blocked=15;
    actor.stop(163,false);
    check(actor.site==-1 && !actor.approaching && !actor.blocked,"release interrupted place");
    Identity calm{{60,20,78},Quiet};
    auto offered=Options{2,-1,false,false}.mask();
    for(int i=0;i<98;++i) {
        unsigned choice=actor.choose(offered,Solo,calm,26);
        check(choice && choice!=actor.last && choice!=actor.previous,"avoid repeating the last two");
        actor.begin(choice,i*600);
        actor.stop(i*600+150,true);
        check(!actor.active && actor.ready>i*600+150,"returns to original controller with a pause");
    }
    check(actor.choose(offered,Pair,calm,26)==0,"no partner");
    Routine partner;
    actor.begin(28,120,30);partner.begin(28,120,25,true);
    check(actor.approach(2450)==partner.approach(2450) && actor.limit==580,"bounded shared approach");
    check(actor.approach(700)==23 && !actor.limit,"nearby partners only turn");
    actor.stop(121,false);
    actor.acknowledge(2,5,7);
    actor.begin(1,30,-1,false,true);
    actor.stop(38,false);
    check(actor.peer==-1 && !actor.directed && !actor.active && actor.ready>38,"incident interrupts an action");
    check(!actor.requested(2,5,7) && actor.requested(2,5,8) &&
          actor.requested(2,6,7) && actor.requested(3,5,7),"single action per world, event and period");
    if(!failed)std::puts("ALL PASS");
    return failed?1:0;
}
