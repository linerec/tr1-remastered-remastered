// Included by quest.cpp. One local scheduler for authored behaviour and
// companion suggestions. No partner, bone, timing or position comes from a model.
#include "neighbour_talk.inl"
namespace habits {
namespace ledger=borough::journal;
using namespace daily;

int freeHands(int i) {
    int arm=freeChain(street::state().slots[i].oid);
    return arm<0?2:arm?1:0;
}
int row(int i) {
    for(size_t k=0;k<g_npc.size();++k)if(g_npc[k].item==i)return int(k);
    return -1;
}
bool freeActor(const NpcRun& r) {
    int i=r.item;
    // people.py seats these ten items in fixed pews. Their authored loops own the legs.
    if((i>=66 && i<=75) || !spar_person(i) || r.walking || r.turning || r.gesture>=0)return false;
    auto& s=bodies[i];
    return !s.guard && !s.attention.remaining && s.mind.mood==spar::Calm &&
        s.reaction.move==spar::Rest && !s.personal.interest &&
        (s.personal.act==encounter::None || s.personal.act==encounter::Notice);
}
bool peaceful() {
    return social::scene.valid && street::state().cabinBytes && !g_ui.bicycle &&
        !fight.alarm;
}
bool onTrip(int i);
int companion(int i,uint8_t* lara) {
    const auto a=street_pose(item_at(i)),player=street_pose(lara);
    float best=100000.f;
    int partner=-1;
    for(const auto& r:g_npc) {
        int j=r.item;
        const bool date=ledger::together(i,j);
        if((ledger::due(i) || ledger::due(j)) && !date)continue;
        if(j==i || seller(j) || !street::person(j) || onTrip(j) || (!date && r.route_moving) || !freeActor(r))continue;
        const auto& s=bodies[j];
        if(s.routine.active || s.personal.friction || s.personal.displaced ||
           life::live.speaker==j || life::live.focus==j)continue;
        const auto b=street_pose(item_at(j));
        if(std::fabs(a.y-b.y)>115)continue;
        const float dist=std::hypot(a.x-b.x,a.z-b.z);
        const float range=std::hypot(player.x-b.x,player.z-b.z);
        if(dist<495 || dist>=2640 || range<1410 || range>3940)continue;
        if(date && (!neighbourTalk::nearSpot(i,ledger::bound[i]->date,1250) ||
                    !neighbourTalk::nearSpot(j,ledger::bound[j]->date,1250)))continue;
        const bool gossip=ledger::news(i,j);
        if(!date && !gossip && s.routine.ready>social::scene.clock)continue;
        float rank=dist-12.f*ledger::affinity(i,j)-(gossip?1100.f:0.f);
        if(rank>=best)continue;
        if(!spar_clear(item_at(i),item_at(j)) || !spar_clear(lara,item_at(j)))continue;
        best=rank;partner=j;
    }
    return partner;
}
struct Situation {
    Options choices;
    int partner=-1;
    uint64_t excluded=0;
    int dest[Telephone+1]{};
    uint64_t mask() const {return choices.mask()&~excluded;}
    void scan(int i,uint8_t* lara) {
        if(choices.meeting || choices.tense || bodies[i].personal.displaced)return;
        auto it=item_at(i);
        const auto p=street_pose(it);
        const int room=at<int16_t>(it,tr1::ITEM_ROOM);
        if((room!=103 && !waterfront(room)) || std::fabs(p.y-2560)>40)return;
        const int oid=street::state().slots[i].oid;
        for(int n=0;n<placeCount;n++){
            const Place& site=places[n];
            if((site.kind==Coast)!=waterfront(room))continue;
            if(seller(i)!=(site.kind==Market) || !site.serves(i,p.x,p.z))continue;
            if(site.exclusive()){
                bool busy=false;
                for(const auto& npc:g_npc){
                    const int other=npc.item;
                    if(other!=i && street::person(other) && bodies[other].routine.site==n){busy=true;break;}
                }
                if(busy)continue;
                if(site.kind!=Market) {
                    // Do not start a walk that will cancel itself at the view boundary.
                    const auto viewer=street_pose(lara);
                    if(std::hypot(site.x-viewer.x,site.z-viewer.z)>4050)continue;
                    int k=row(i);
                    if(k<0 || patrol_occupied(size_t(k),lara,site.x,site.z) ||
                       !patrol_clear(it,g_script.npcs[k],site.x,site.z))continue;
                }
            }
            if(int prev=dest[site.kind]){
                const auto& old=places[prev-1];
                if(std::hypot(old.x-p.x,old.z-p.z)<=std::hypot(site.x-p.x,site.z-p.z))continue;
            }
            dest[site.kind]=n+1;
            for(const auto& a:library)if(a.context==site.kind){
                auto* clip=poses::bank().find(oid,a.clip);
                if(clip && clip->frames.front().n==street::state().rigs[oid].n)choices.nearby|=bit(a.id);
            }
        }
    }
};
Situation context(int i,float distance,uint8_t* lara) {
    const bool tense=bodies[i].personal.friction>0 && distance<1450;
    const bool meeting=distance<1450;
    int j=!seller(i) && !tense && !meeting && !bodies[i].personal.displaced && social::scene.clock>=social::scene.nextPair?
          companion(i,lara):-1;
    Situation situation{{freeHands(i),j<0?-1:freeHands(j),meeting,tense},j};
    if(borough::shaken(i) || borough::shaken(j)){
        // Only cautious gestures during the aftermath. Keep the pair's
        // turn-taking, but suppress the stock jokes and sightseeing.
        if(!tense){
            uint64_t quiet=bit(2)|bit(9)|bit(14)|bit(15)|bit(19);
            if(j>=0 && !(borough::shaken(i) && borough::day.people[i].checkedIn) &&
                      !(borough::shaken(j) && borough::day.people[j].checkedIn))quiet|=bit(28)|bit(31);
            situation.excluded=~quiet;
        }
    }else situation.scan(i,lara);
    // Neighbours may join an exchange but should never mirror the same idle.
    auto b=street_pose(item_at(i));
    for(const auto& npc:g_npc) {
        int other=npc.item;
        if(other==i || !street::person(other))continue;
        const auto& r=bodies[other].routine;
        if(!r.active)continue;
        auto point=street_pose(item_at(other));
        if(std::fabs(b.y-point.y)<200 && std::hypot(b.x-point.x,b.z-point.z)<3100)
            situation.excluded|=bit(r.active);
    }
    return situation;
}
namespace jobs {uint64_t offer(int i);bool owns(int i);}
uint64_t offered(int i,uint8_t* lara) {
    if(jobs::owns(i) || onTrip(i))return 0;
    if(!peaceful() || !street::person(i) || bodies[i].routine.peer>=0)return 0;
    int k=row(i);
    if(k<0 || !freeActor(g_npc[k]))return 0;
    auto p=street_pose(lara),b=street_pose(item_at(i));
    const float d=std::hypot(p.x-b.x,p.z-b.z);
    if(std::fabs(p.y-b.y)>170 || d<506 || d>4100 || !spar_clear(lara,item_at(i)))return 0;
    if(d<1800 && (fight.busy || fight.swing.active() || fight.recoil>=0))return 0;
    return context(i,d,lara).mask()|jobs::offer(i);
}
void finish(int i,bool completed,bool restore) {
    auto& r=bodies[i].routine;
    if(!r.active)return;
    if(!r.reply && cfg_testing())
        log("routine: %d %s %s",i,library[r.active-1].name,completed?"done":"interrupted");
    r.stop(social::scene.clock,completed);
    if(!restore || !spar_person(i))return;
    int k=row(i);
    if(k>=0 && !g_npc[k].walking && !g_npc[k].turning && g_npc[k].gesture<0 &&
       !bodies[i].attention.remaining && bodies[i].mind.mood==spar::Calm &&
       at<int16_t>(item_at(i),tr1::ITEM_ANIM)==street::state().slots[i].anim)
        npc_set_anim(item_at(i),g_npc[k].base+(std::max)(0,g_script.npcs[k].anim_idle));
}
// Cancel both halves together. Never overwrite a quest, flinch or fall that took priority.
void stop(int i,bool completed,bool restore) {
    int j=bodies[i].routine.peer;
    finish(i,completed,restore);
    if(street::person(j) && bodies[j].routine.peer==i)finish(j,completed,true);
}
#include "errands.inl"
#include "town_trips.inl"
bool onTrip(int i){return i>=0 && i<street::capacity && trips[i].trip;}
void interrupted(int i) {
    if(jobs::owns(i)){jobs::end(jobs::marketActor(i),false,i);return;}
    if(street::person(i) && bodies[i].routine.active)stop(i,false,false);
}
bool stillValid(int i,const daily::Script& a,float d,uint8_t* lara) {
    auto& r=bodies[i].routine;
    if(r.directed) {
        auto p=life::plan(i);
        if(!p || r.requested(p->session,p->revision,p->stage))return false;
    }
    if(r.site>=0) {
        const int room=at<int16_t>(item_at(i),tr1::ITEM_ROOM);
        if(a.context==Coast?!waterfront(room):room!=103)return false;
        if(d<840 && (a.context!=Seat || r.approaching))return false;
        if(!r.approaching && places[r.site].exclusive()) {
            auto p=street_pose(item_at(i));
            if(std::hypot(p.x-places[r.site].x,p.z-places[r.site].z)>68)return false;
        }
    }
    if(a.context==Meet || a.context==Tense)return d<1760;
    if(a.context==Solo && d<1250 && !r.met && r.arrived>20 && !r.directed)return false;
    if(a.context!=Pair)return true;
    const int j=r.peer;
    if(!spar_person(j) || bodies[j].routine.peer!=i || bodies[j].routine.active!=a.id || d<1100)return false;
    const auto b=street_pose(item_at(j)),p=street_pose(lara);
    return std::hypot(b.x-p.x,b.z-p.z)>1100 && spar_clear(item_at(i),item_at(j));
}
// A whole take keeps its weight shift across the beats. Short exchanges can
// instead use individual takes, returning to neutral at speaker changes.
const char* take(street::Gesture g) {
    switch(g){
    case street::Wave:return "daily.greet";
    case street::Chuckle:return "daily.laugh";
    case street::Present:case street::Emphasise:return "daily.chat";
    case street::Point:return "daily.point";
    case street::Listen:return "daily.listen";
    case street::WatchTime:return "daily.watch";
    case street::Dust:return "daily.dust";
    case street::CalmDown:return "daily.calm";
    default:return nullptr;
    }
}
bool play(street::Frame& frame,const street::Frame& idle,int oid,const daily::Script& script,
          const Beat& beat,int elapsed,int phase) {
    const char* name=script.clip?script.clip:take(beat.gesture);
    const auto* clip=name?poses::bank().find(oid,name):nullptr;
    if(!clip || clip->frames.front().n!=idle.n)return false;
    const int t=script.clip?elapsed:phase;
    const int end=(script.clip?script.length():beat.ticks)-1;
    const float u=std::fmin(1.f,float((std::min)(t,end-t))/float((std::min)(13,end/4)));
    frame=idle;
    auto key=clip->sample(float(t)*(clip->size()-1)/end);
    street::blend(frame,idle,key,u*u*(3-2*u));
    return true;
}
bool approach(size_t k,uint8_t* it,uint8_t* lara,const street::Frame& idle) {
    const int i=g_npc[k].item;
    auto& s=bodies[i];
    auto& r=s.routine;
    const auto& target=places[r.site];
    const int now=social::scene.clock;
    const auto p=street_pose(it);
    const float dx=target.x-p.x,dz=target.z-p.z,dist=std::hypot(dx,dz);
    const bool walk=!target.stationary() && target.kind!=Market && dist>6;
    if(!walk && !target.serves(i,p.x,p.z)) {stop(i,false,true);return false;}
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    const int16_t aim=walk || (target.stationary() && target.kind!=Coast)?
        yaw_to(dx,dz):yaw_to(target.fx,target.fz);
    yaw=turn_toward(yaw,aim,0x590);
    if(!walk && yaw==aim) {
        r.approaching=false;r.start=now+1;s.pace={};
        if(cfg_testing())log("routine: %d at place %d (%.0f %.0f) after %.0f",i,r.site,p.x,p.z,r.travel);
    }
    auto& frame=s.body.out;
    frame=idle;
    if(walk && std::abs(int(int16_t(aim-yaw)))<0x700){
        const float stride=std::fmin(dist,std::fmax(1.f,s.pace.advance(22.f,dist)));
        if(social::step(k,it,lara,dx*stride/dist,dz*stride/dist)){
            const auto q=street_pose(it);
            r.travel+=std::hypot(q.x-p.x,q.z-p.z);
            r.blocked=0;
            if(!s.personal.displaced){
                s.personal.homeX=p.x;s.personal.homeZ=p.z;s.personal.displaced=true;
            }
            spar::Mind walkPose{};
            walkPose.mood=spar::Return;walkPose.travel=r.travel;
            const int oid=street::state().slots[i].oid;
            if(!stroll_pose(oid,frame,r.travel,dist))
                spar_pose(street::state().rigs[oid],frame,walkPose,true,freeHands(i)<2);
        }else ++r.blocked;
    }
    if(now-r.start>165 || r.blocked>17){stop(i,false,true);return false;}
    update_body(it,i,s);
    return true;
}
void exchange(int item,const Routine& r,const daily::Script& script,int t){
    if(script.context!=Pair || r.reply || t<0)return;
    const bool second=t==script.lead[0].ticks+8;
    if(t!=6 && !second)return;
    if(neighbourTalk::exchange(item,r.peer,second,borough::shaken(item)||borough::shaken(r.peer)))return;
    struct Lines { unsigned action;const wchar_t* words[4]; };
    static constexpr Lines all[]={
#include "../build/resident_lines.inc"
    };
    const int speaker=second?r.peer:item;
    if(borough::shaken(item) || borough::shaken(r.peer)){
        const bool ko=!_wcsicmp(g_lang,L"ko");
        residents::Memory own;
        borough::journal::publish(speaker,own);
        const auto& note=own.events[0];
        const wchar_t* line=ko?L"\uad1c\ucc2e\uc544\uc694? \ub2e4\uce5c \ub370\ub294\uc694?":L"Are you all right? Are you hurt?";
        if(second){
            if(!borough::shaken(speaker))line=ko?L"\ub124. \ubb34\uc2a8 \uc77c\uc778\ub370\uc694?":L"Yes. What's happened?";
            else if(note.sense==residents::Saw)line=ko?L"\ub124. \uc81c \ub208\uc55e\uc5d0\uc11c \uadf8\ub7ac\uc5b4\uc694.":L"Yes. It happened right in front of me.";
            else line=ko?L"\ub124. \uc804 \uc18c\ub9ac\ub9cc \ub4e4\uc5c8\uc5b4\uc694.":L"Yes. I only heard the noise.";
        }
        borough::record(speaker,borough::name(speaker),line);
        if(second){
            borough::day.people[item].checkedIn=borough::day.people[r.peer].checkedIn=true;
            if(cfg_testing())log("town: neighbours %d and %d checked in",item,r.peer);
        }
        return;
    }
    int hour=town::minutes(borough::day.ticks)/60%24;
    const int select=hour<12 && hour>=5?0:hour<17 && hour>=12?1:2;
    int n=0;
    for(const auto& pair:all)if(pair.action==script.id && n++==select){
        const int slot=(!_wcsicmp(g_lang,L"ko")?2:0)+(second?1:0);
        borough::record(speaker,borough::name(speaker),pair.words[slot]);
        break;
    }
}
// Return to the agreed corner. Reuse the same floor, crowd and wall checks
// as an errand. A moving resident can miss a date rather than warp across town.
bool travelToDate(size_t k,uint8_t* it,uint8_t* lara){
    const int i=g_npc[k].item;
    const auto& date=ledger::bound[i]->date;
    const auto here=street_pose(it);
    const float dx=float(date.x)-here.x,dz=float(date.z)-here.z;
    const float d=std::hypot(dx,dz);
    if(d<=720 || d>4200)return false;
    auto& s=bodies[i];
    const auto& slot=street::state().slots[i];
    auto& frame=s.body.out;
    if(!read_pose(g_npc[k].base+(std::max)(0,g_script.npcs[k].anim_idle),-1,street::state().rigs[slot.oid].n,frame))return false;
    static jobs::Walker feet[street::capacity];
    static uint32_t appointments[street::capacity]{};
    auto& w=feet[i];
    if(appointments[i]!=date.due){appointments[i]=date.due;w={};}
    if(w.blocked>32 || !jobs::walk(w,k,it,lara,int(date.x-485*dx/d),int(date.z-485*dz/d),yaw_to(dx,dz),false,frame))return false;
    g_npc[k].route_moving=false;
    update_body(it,i,s);
    return true;
}
bool tick(size_t k,uint8_t* it,uint8_t* lara) {
    auto& npc=g_npc[k];
    const int i=npc.item;
    if(!street::person(i))return false;
    if(jobs::owns(i))return jobs::tick(k,it,lara);
    auto& s=bodies[i];
    auto& r=s.routine;
    auto& scene=social::scene;
    const int now=scene.clock;
    const auto b=street_pose(it),player=scene.now;
    float d=std::hypot(b.x-player.x,b.z-player.z);
    if(d>1850) {
        if(r.away<74)++r.away;
        if(r.away>=74)r.met=false;
    } else r.away=0;
    const bool alarm=d<1800 && (fight.busy || fight.swing.active() || fight.recoil>=0);
    if(!peaceful() || alarm || !freeActor(npc) || d>4100 || d<506 || std::fabs(player.y-b.y)>170) {
        r.arrived=0;
        if(r.active)stop(i,false,true);
        return false;
    }
    if(r.arrived<300)++r.arrived;
    if(s.personal.friction!=r.grievance){r.met=false;r.grievance=s.personal.friction;}
    const auto* plan=life::plan(i);
    const bool fresh=plan && r.requested(plan->session,plan->revision,plan->stage);
    if(fresh)r.acknowledge(plan->session,plan->revision,plan->stage);
    unsigned request=fresh?plan->action:0;
    if(request && r.active && r.peer<0 && r.active!=request)stop(i,false,true);
    if(!r.active) {
        const bool date=ledger::due(i) && !borough::shaken(i);
        if(date && travelToDate(k,it,lara))return true;
        if(date && neighbourTalk::nearSpot(i,ledger::bound[i]->date,1050))
            ledger::bound[i]->date.waited=ledger::clock();
        const bool greeting=d<1450 && !r.met;
        const int offset=int(crowd::detail::mix(unsigned(i))%76);
        if(!request && !date && (jobs::waiting(i) || now<r.ready || r.arrived<(greeting?18+offset%11:42+offset)))return false;
        const bool passing=!date && npc.route_moving && (!greeting || d>1090);
        // The esplanade has long continuous patrols. Permit a break along
        // the seaward pavement, without stopping walkers in a crossing.
        const bool meetOnRoute=passing && d<2880 && now>r.ready+315 && borough::day.people[i].today.duty!=town::Deliver;
        if(!request && passing && !waterfront(at<int16_t>(it,tr1::ITEM_ROOM)) && !meetOnRoute)return false;
        if(!request && !greeting && ((now+offset)%15))return false;
        if(!spar_clear(lara,it))return false;
        const auto env=context(i,d,lara);
        const uint64_t mask=env.mask();
        if(date && !greeting && env.partner<0)return false;
        if(!request && passing && !(meetOnRoute && env.partner>=0) && (!(mask&env.choices.nearby) || (r.turn && now<r.ready+540)))return false;
        if(env.partner>=0 && (date || ledger::news(i,env.partner)))request=0;
        unsigned chosen=(mask&bit(request))?request:0;
        const bool directed=chosen!=0;
        if(!chosen) {
            if(request)return false;
            auto who=social::identity(i,g_script.npcs[k]);
            Context preferred=Solo;
            if(env.choices.tense) {
                if(!env.choices.meeting || r.met)return false;
                preferred=Tense;
            }else if(greeting) {
                if(std::hypot(player.x-scene.last.x,player.z-scene.last.z)>7)return false;
                preferred=Meet;
            }else if(env.partner>=0 && (date || ledger::news(i,env.partner) || meetOnRoute || borough::shaken(i) || (!r.turn && d<2900))
                     && r.choose(mask,Pair,who,i))preferred=Pair;
            else if((mask&env.choices.nearby) && (passing || r.turn%3!=1 ||
                (env.dest[Phone] && !(bit(r.last)&mask&env.choices.nearby)))){
                for(Context c:{Seat,Market,Phone,Clock,Memorial,Coast}){
                    if(r.choose(mask,c,who,i)){preferred=c;break;}
                }
            }else if(env.partner>=0 && (r.turn==0 || (i+int(r.turn))%2==0)
                     && r.choose(mask,Pair,who,i))preferred=Pair;
            if(preferred==Solo && npc.site>=0 && npc.route.waiting && npc.route.advance &&
               npc.route.wait_ticks>0 && !borough::shaken(i) && mask)
                chosen=rounds::task(npc.site,npc.route.target,mask&~bit(r.last));
            if(!chosen)chosen=r.choose(mask,preferred,who,i);
        }
        if(!chosen)return false;
        const auto& script=library[chosen-1];
        int j=script.context==Pair?env.partner:-1;
        r.begin(chosen,now,j,false,directed);
        if(script.context>=Seat){
            r.site=env.dest[script.context]-1;
            r.approaching=true;
        }
        if(j>=0) {
            auto& peer=bodies[j].routine;
            peer.begin(chosen,now,i,true);
            const auto p=street_pose(item_at(j));
            const float gap=std::hypot(b.x-p.x,b.z-p.z);
            r.start+=r.approach(gap);
            peer.start+=peer.approach(gap);
            scene.nextPair=r.start+script.length()+64;
        }
        if(script.context==Tense)r.met=true;
        if(cfg_testing())log("routine: %d %s %s peer %d",i,script.name,directed?"plan":"local",j);
    }
    const auto& script=library[r.active-1];
    // A quiet approach gets a glance, then the resident rises over the
    // authored final beat. Collisions and urgent events still preempt this.
    if(script.context==Seat && !r.approaching && !r.leaving && d<1110 && now-r.start>84){
        r.leaving=true;
        r.start=(std::min)(r.start,now-script.length()+script.lead[2].ticks);
        if(cfg_testing())log("routine: %d rising for a visitor",i);
    }
    const int elapsed=r.approaching?0:now-r.start;
    if(!stillValid(i,script,d,lara) || (!(elapsed%9) && !spar_clear(lara,it))) {
        stop(i,false,true);
        return false;
    }
    exchange(i,r,script,elapsed);
    int t=elapsed;
    const auto* beat=script.sample(t,r.reply);
    if(!beat && elapsed>=0) {
        const bool visitor=r.leaving;
        stop(i,true,true);
        if(visitor)r.ready=now+12;
        return false;
    }
    const auto slot=street::state().slots[i];
    const auto& rig=street::state().rigs[slot.oid];
    street::Frame idle{};
    if(!read_pose(npc.base+(std::max)(0,g_script.npcs[k].anim_idle),-1,rig.n,idle)) {
        stop(i,false,true);
        return false;
    }
    npc.route_moving=false;npc.route_anim=0;
    if(r.approaching)return approach(k,it,lara,idle);
    if(script.context!=Solo && r.site<0) {
        auto target=r.peer<0?player:street_pose(item_at(r.peer));
        auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
        const auto want=yaw_to(target.x-b.x,target.z-b.z);
        yaw=turn_toward(yaw,want,0x600);
        if(elapsed<0) {
            // Never slide through a blocked frontage or push an actor aside.
            const float gap=std::hypot(target.x-b.x,target.z-b.z);
            bool moved=false;
            if(gap>986 && r.travel+1<r.limit && std::abs(int(int16_t(want-yaw)))<0x800) {
                const float stride=std::fmin(gap-980,std::fmin(r.limit-r.travel,
                    s.pace.advance(21.f,r.limit-r.travel)));
                moved=social::step(k,it,lara,(target.x-b.x)*stride/gap,(target.z-b.z)*stride/gap);
                if(moved) {
                    auto pos=street_pose(it);
                    r.travel+=std::hypot(pos.x-b.x,pos.z-b.z);
                    if(!s.personal.displaced) {
                        s.personal.homeX=b.x;s.personal.homeZ=b.z;s.personal.displaced=true;
                    }
                }
            }
            auto& frame=s.body.out;
            frame=idle;
            if(moved){
                spar::Mind walk{};
                walk.mood=spar::Return;walk.travel=r.travel;
                if(!stroll_pose(slot.oid,frame,r.travel,r.limit-r.travel))
                    spar_pose(rig,frame,walk,true,freeHands(i)<2);
            }
            if(cfg_testing() && elapsed==-1)
                log("routine: %d approached %d by %.0f",i,r.peer,r.travel);
            update_body(it,i,s);
            return true;
        }
    }
    s.pace={};
    const int hands=freeHands(i);
    const int side=hands==1?(freeChain(slot.oid)==10?1:-1):((i+r.turn)%2?1:-1);
    auto& frame=s.body.out;
    if(!play(frame,idle,slot.oid,script,*beat,elapsed,t))
        street::gesturePose(frame,idle,rig,beat->gesture,float(t)/float(beat->ticks-1),
                            side,hands==0,hands==1);
    if(script.context==Seat && elapsed>74 && elapsed<script.length()-36)
        social::glance(frame,rig,s.personal.look*.65f);
    std::memcpy(frame.bounds,idle.bounds,sizeof(idle.bounds));
    update_body(it,i,s);
    return true;
}
} // namespace habits
