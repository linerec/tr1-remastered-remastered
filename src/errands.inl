// Included inside habits, after the ordinary routine stop/restore helpers.
// One clock per activity. Commit contacts only after both actors have posed.
namespace jobs {
using namespace errands;
constexpr unsigned buying=48,selling=49,calling=50;
static_assert(library[buying-1].context==Purchase && library[selling-1].context==SaleDesk &&
              library[calling-1].context==Telephone && library[calling-1].length()==callEnd &&
              library[buying-1].length()==saleEnd && library[selling-1].length()==saleEnd,"errand catalogue");
struct Walker {
    int homeX=0,homeZ=0,waypoint=0,blocked=0;
    bool arrived=false,drawn=false;
    float travel=0;
};
struct Task {
    int started=0,time=-1,ready=0;
    bool active=false,returning=false;
    Walker lead,other;
    void begin(int now) {
        *this={};
        active=true;started=now;
    }
};
struct District {
    Task market,phone;
    Sale sale;
    int wait=0,calls=0;
} district;

void reset(){
    district={};
    dressing::reset();
    props::channel().publish({});
    props::channel().available=false;
}
bool marketActor(int i){
    return district.market.active && (i==customer || i==district.sale.vendor);
}
bool owns(int i){
    return marketActor(i) || (i==caller && district.phone.active);
}
bool possible(int i,unsigned id){
    if(!street::person(i) || !spar_person(i) || borough::shaken(i))return false;
    const int k=row(i);
    if(k<0 || !freeActor(g_npc[k]) || life::live.speaker==i)return false;
    const auto& s=bodies[i];
    if(s.routine.active || s.personal.displaced || s.personal.friction)return false;
    const auto* plan=life::plan(i);
    const auto& r=s.routine;
    const bool requested=plan && plan->action && r.requested(plan->session,plan->revision,plan->stage);
    if(requested && plan->action!=id)return false;
    // An idle stallholder may serve a waiting shopper between routine chores.
    if(!requested && id!=selling && r.ready>social::scene.clock)return false;
    if(at<int16_t>(item_at(i),tr1::ITEM_ROOM)!=103)return false;
    const auto pos=street_pose(item_at(i));
    if(std::fabs(pos.y-2560)>30 || std::hypot(pos.x-social::scene.now.x,pos.z-social::scene.now.z)<930)return false;
    const auto& a=library[id-1];
    const int oid=street::state().slots[i].oid;
    auto clip=poses::bank().find(oid,a.clip);
    return a.hands<=freeHands(i) && clip && clip->size()==(id==calling?callEnd:saleEnd)/2+1 &&
        clip->frames.front().n==street::state().rigs[oid].n;
}
bool inRange(int x,int z,int range){
    const auto& p=social::scene.now;
    return std::fabs(p.y-2560)<220 && std::hypot(p.x-x,p.z-z)<range;
}
bool enabled(){
    return peaceful() && rock_mod.on && props::channel().available &&
           !fight.busy && !fight.swing.active() && fight.recoil<0;
}
constexpr int queued=-2;
bool waiting(int i){return i==customer && district.wait>0;}
int vendorForVisit(){
    const auto& d=district;
    const int hour=town::minutes(borough::day.ticks)/60%24;
    if(hour<7 || hour>=19 || d.market.active || d.market.ready>social::scene.clock || d.sale.wallet<price ||
       !inRange(13056,51507,3000) || !possible(customer,buying))return -1;
    const auto p=street_pose(item_at(customer));
    if(std::hypot(p.x-13312,p.z-46694)>320)return -1;
    for(int a=0;a<2;++a){
        const int first=d.sale.preferred;
        if(a && d.sale.waitForTurn(bodies[first].routine.active!=0,d.wait))return queued;
        const int vendor=a?(first==32?33:32):first;
        if(!possible(vendor,selling))continue;
        const auto q=street_pose(item_at(vendor));
        if(std::hypot(q.x-counter(vendor),q.z-52070)<75)return vendor;
    }
    return -1;
}
bool canPhone(){
    if(district.phone.active || district.phone.ready>social::scene.clock ||
       !inRange(19498,39475,3840) || !possible(caller,calling))return false;
    const auto p=street_pose(item_at(caller));
    return places[7].serves(caller,p.x,p.z);
}
uint64_t offer(int i){
    if(!enabled())return 0;
    if(i==caller)return canPhone()?bit(calling):0;
    if(i!=customer && i!=32 && i!=33)return 0;
    int vendor=vendorForVisit();
    return vendor<0?0:i==customer?bit(buying):i==vendor?bit(selling):0;
}
void enlist(Walker& w,int i,unsigned id,int peer=-1){
    auto p=street_pose(item_at(i));
    w.homeX=int(p.x);w.homeZ=int(p.z);
    auto& r=bodies[i].routine;
    const auto* plan=life::plan(i);
    const bool directed=plan && plan->action==id && r.requested(plan->session,plan->revision,plan->stage);
    if(directed)r.acknowledge(plan->session,plan->revision,plan->stage);
    r.begin(id,social::scene.clock,peer,id==selling,directed);
    if(id==calling)r.site=7;
    if(id==selling)r.site=i-28;
    bodies[i].pace={};
}
void release(int i,const Walker& w,bool done,int interrupted){
    auto& s=bodies[i];
    finish(i,done,i!=interrupted);
    s.pace={};
    if(!done && street::person(i) && spar_person(i) && s.mind.mood==spar::Calm){
        auto p=street_pose(item_at(i));
        if(std::hypot(p.x-w.homeX,p.z-w.homeZ)>24){
            s.personal.homeX=float(w.homeX);s.personal.homeZ=float(w.homeZ);s.personal.displaced=true;
        }
    }
}
void end(bool shop,bool done,int interrupted=-1){
    auto& d=district;
    auto& task=shop?d.market:d.phone;
    if(!task.active)return;
    const int now=social::scene.clock;
    release(shop?customer:caller,task.lead,done,interrupted);
    if(shop){
        release(d.sale.vendor,task.other,done,interrupted);
        d.sale.close();
    }
    task.active=false;
    task.ready=now+(done?(shop?845:1150):224);
    if(cfg_testing())log("errand: %s %s tick %d wallet %d",shop?"market":"phone",
                         done?"complete":"interrupted",task.time,d.sale.wallet);
}
void begin(){
    auto& d=district;
    const int now=social::scene.clock;
    const bool live=enabled();
    for(bool shop:{true,false}){
        auto& task=shop?d.market:d.phone;
        if(!task.active)continue;
        task.lead.drawn=task.other.drawn=false;
        if(!live || now-task.started>(shop?1280:630) ||
           !(shop?inRange(13056,50500,8700):inRange(19498,39475,6500)))end(shop,false);
    }
    if(!live){d.wait=0;return;}
    const int vendor=vendorForVisit();
    if(vendor==queued && !d.wait && cfg_testing())log("errand: waiting for stallholder %d",d.sale.preferred);
    d.wait=vendor==queued?d.wait+1:0;
    if(vendor>=0 && d.sale.start(vendor)){
        d.market.begin(now);
        enlist(d.market.lead,customer,buying,vendor);
        enlist(d.market.other,vendor,selling,customer);
        if(cfg_testing())log("errand: market shopper %d seller %d",customer,vendor);
    }
    if(canPhone()){
        d.phone.begin(now);
        enlist(d.phone.lead,caller,calling);
        ++d.calls;
        if(cfg_testing())log("errand: phone caller %d",caller);
    }
}
bool walk(Walker& w,size_t k,uint8_t* it,uint8_t* lara,int x,int z,int16_t face,bool via,street::Frame& frame){
    const int i=g_npc[k].item;
    const auto p=street_pose(it);
    const float dx=x-p.x,dz=z-p.z,gap=std::hypot(dx,dz);
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    int16_t target=gap>3?yaw_to(dx,dz):face;
    if(gap<=3 && via){++w.waypoint;return true;}
    yaw=turn_toward(yaw,target,0x590);
    if(gap<=3){
        w.arrived=yaw==face;
        bodies[i].pace={};
        return true;
    }
    if(std::abs(int(int16_t(yaw-target)))>=0x740)return true;
    const float stride=std::fmin(gap,std::fmax(1.f,bodies[i].pace.advance(24.f,via?gap+380:gap)));
    if(social::step(k,it,lara,dx*stride/gap,dz*stride/gap)){
        auto q=street_pose(it);
        w.travel+=std::hypot(q.x-p.x,q.z-p.z);
        w.blocked=0;
        stroll_pose(street::state().slots[i].oid,frame,w.travel,via?gap+380:gap);
    }else if(++w.blocked>32){
        if(cfg_testing())log("errand: blocked %d at %.0f %.0f going %d %d",i,p.x,p.z,x,z);
        return false;
    }
    return true;
}
bool tick(size_t k,uint8_t* it,uint8_t* lara){
    auto& d=district;
    auto& npc=g_npc[k];
    const int i=npc.item;
    const bool shop=i!=caller;
    auto& task=shop?d.market:d.phone;
    auto& w=i==d.sale.vendor?task.other:task.lead;
    auto& s=bodies[i];
    auto pos=street_pose(it);
    const auto slot=street::state().slots[i];
    const auto& rig=street::state().rigs[slot.oid];
    const int id=i==caller?calling:i==customer?buying:selling;
    auto clip=poses::bank().find(slot.oid,library[id-1].clip);
    street::Frame stand{};
    if(!freeActor(npc) || !clip || s.routine.active!=unsigned(id) || at<int16_t>(it,tr1::ITEM_ROOM)!=103 ||
       std::hypot(pos.x-social::scene.now.x,pos.z-social::scene.now.z)<495 ||
       !read_pose(npc.base+(std::max)(0,g_script.npcs[k].anim_idle),-1,rig.n,stand)){
        end(shop,false);return false;
    }
    npc.route_moving=false;npc.route_anim=0;
    auto& frame=s.body.out;
    frame=stand;
    const int vendor=d.sale.vendor;
    const int t=task.time;
    const int side=sign(vendor);
    if(t<0 || task.returning){
        const bool via=i==customer && w.waypoint<2;
        int x=w.homeX,z=w.homeZ;
        int16_t face=npc.home_yaw;
        if(!task.returning){
            x=i==caller?19498:i==customer?buyerX(vendor):sellerX(vendor);
            z=i==caller?39475:52070;
            face=i==caller?-16384:i==customer?int16_t(-side*16384):int16_t(-32768);
        }
        if(via){
            const bool outer=(w.waypoint==0)!=task.returning;
            x=outer?13056:buyerX(vendor);z=outer?48990:51050;
        }
        if(!w.arrived && !walk(w,k,it,lara,x,z,face,via,frame)){
            end(shop,false);return false;
        }
        if(i==vendor && w.arrived && !task.returning){
            const int q=(social::scene.clock-task.started)%120;
            if(auto idle=poses::bank().find(slot.oid,"daily.tidy")){
                auto f=idle->sample(q*(idle->size()-1)/119.f);
                street::blend(frame,stand,f,ease(float((std::min)(q,119-q))/15.f));
            }
        }
    }else{
        if(i==vendor){
            const float turn=phase(t,71,103);
            at<int16_t>(it,tr1::ITEM_ROT_Y)=int16_t(32768-side*int(16384*turn));
        }
        const auto f=clip->sample(t*.5f);
        const int limit=shop?saleEnd:callEnd;
        const float weight=ease(float((std::min)(t,limit-t))/14);
        street::blend(frame,stand,f,weight);
    }
    std::memcpy(frame.bounds,stand.bounds,sizeof(stand.bounds));
    update_body(it,i,s);
    w.drawn=true;
    return true;
}
street::V hand(int i,int joint){
    const auto& slot=street::state().slots[i];
    return grip(street::state().rigs[slot.oid],bodies[i].body.out,street_pose(item_at(i)),joint);
}
void overhear(int i,const wchar_t* en,const wchar_t* ko){
    borough::record(i,borough::name(i),!_wcsicmp(g_lang,L"ko")?ko:en);
}
void cue(int i,const char* name){
    auto& sc=social::scene;
    const auto p=street_pose(item_at(i));
    if(std::hypot(p.x-sc.now.x,p.z-sc.now.z)>3200)return;
    const bool played=sound::play(name);
    if(cfg_testing() && !played)log("errand: unavailable %s",name);
}
void drawSale(props::Scene& scene,int vendor,int t){
    auto& sale=district.sale;
    auto seller=hand(vendor,10),buyer=hand(customer,7);
    if(t==errands::pick || t==pass || t==pay){
        if(cfg_testing())log("errand: %s separation %.1f",t==errands::pick?"pick":t==pass?"pass":"pay",
            street::norm(t==errands::pick?seller-pile(vendor):t==pass?seller-buyer:hand(customer,10)-hand(vendor,7)));
    }
    if(sale.advance(t)){
        cue(customer,"errand_change");
        if(cfg_testing())log("errand: paid once %d pence, balance %d",price,sale.wallet);
    }
    if(t==bite)cue(customer,"errand_bite");
    if(vendor==33){
        if(t==13)overhear(customer,L"Are these local?",L"\uc774\uac70 \uc5ec\uae30\uc11c \ub09c \uac74\uac00\uc694?");
        if(t==98)overhear(vendor,L"Since Tuesday.",L"\ud654\uc694\uc77c\ubd80\ud130 \uc5ec\uae30 \uc788\uc5c8\uc8e0.");
        if(t==190)overhear(customer,L"Longer than me, then.",L"\uc800\ubcf4\ub2e4 \uc624\ub798\ub410\ub124\uc694.");
    }else{
        if(t==13)overhear(customer,L"An apple, please.",L"\uc0ac\uacfc \ud558\ub098 \uc8fc\uc138\uc694.");
        if(t==98)overhear(vendor,L"Thirty pence. No charge for the stalk.",L"30\ud39c\uc2a4\uc608\uc694. \uaf2d\uc9c0\ub294 \uacf5\uc9dc\uace0\uc694.");
        if(t==190)overhear(customer,L"Quite generous of you.",L"\uc778\uc2ec\ub3c4 \ud6c4\ud558\uc2dc\ub124\uc694.");
    }
    if(t<errands::pick)scene.apple(pile(vendor));
    else if(sale.fruit(t)!=Owner::Pocket){
        street::V fruit=lerp(seller,buyer,phase(t,129,139));
        fruit.y-=23*phase(t,errands::pick,errands::pick+13)*(1-phase(t,260,287));
        scene.apple(fruit,1-.32f*phase(t,bite,bite+8));
    }
    if(sale.cash(t)!=Owner::Pocket){
        auto c=lerp(hand(customer,10),hand(vendor,7),phase(t,199,209));
        scene.coin(c+street::V{0,-27,0});
    }
}
void advance(Task& task,bool shop){
    if(!task.lead.drawn || (shop && !task.other.drawn)){
        end(shop,false);return;
    }
    if(task.time<0 || task.returning){
        if(!task.lead.arrived || (shop && !task.other.arrived))return;
        if(task.returning){end(shop,true);return;}
        if(cfg_testing())log("errand: %s reached",shop?"market":"phone");
        task.time=0;
    }else if(++task.time>(shop?saleEnd:callEnd)){
        task.returning=true;
        for(auto w:{&task.lead,&task.other}){
            w->arrived=false;w->waypoint=0;w->travel=0;
        }
    }
}
void finishTick(){
    auto& d=district;
    props::Scene scene;
    if(g_sess.level==0 && street::state().ready && street::state().cabinBytes &&
       poses::bank().find(148,"daily.call") && rock_mod.on){
        if(inRange(13056,51507,8200)){
            for(int vendor:{32,33}){
                if(d.sale.vendor==vendor && d.market.time>=0 && !d.market.returning &&
                   d.market.lead.drawn && d.market.other.drawn)drawSale(scene,vendor,d.market.time);
                else if(d.sale.vendor!=vendor || !d.sale.settled)scene.apple(pile(vendor));
            }
        }
        if(inRange(19498,39475,7250)){
            const int t=d.phone.active && d.phone.lead.drawn?d.phone.time:-1;
            auto p=cradle;
            if(t>=lift && t<hang)p=hand(caller,10);
            scene.phone(p,receiver(t));
            if(t==lift)cue(caller,"errand_lift");
            if(t==hang)cue(caller,"errand_hook");
            if(t>=76 && t<=124 && (t-76)%8==0){
                char key[]="errand_key0";
                key[10]+=char((t-76)/8);
                cue(caller,key);
            }
            if(d.calls%2==0){
                if(t==144)overhear(caller,L"I'm calling about the phone box.",L"\uacf5\uc911\uc804\ud654 \ubd80\uc2a4 \ub54c\ubb38\uc5d0 \uc804\ud654\ub4dc\ub838\ub294\ub370\uc694.");
                if(t==241)overhear(caller,L"No, the door's still stuck.",L"\uc544\ub1e8. \ubb38\uc740 \uc544\uc9c1\ub3c4 \uc548 \uc5f4\ub824\uc694.");
            }else{
                if(t==144)overhear(caller,L"Yes, Mum. I'm still at work.",L"\ub124, \uc5c4\ub9c8. \uc544\uc9c1 \uc77c\ud558\uace0 \uc788\uc5b4\uc694.");
                if(t==241)overhear(caller,L"No. That's the town clock.",L"\uc544\ub1e8. \uadf8\uac74 \uc2dc\uacc4\ud0d1 \uc885\uc18c\ub9ac\uace0\uc694.");
            }
        }
    }
    if(story::state().inHome && rock_mod.on){
        const GameWorld w;
        const auto here=street_pose(tr1::lara_item());
        // Both doorways can be seen independently of the desk and Lara.
        scene.doorsLocked=!w.flag("door_open");
        if(std::fabs(here.y+1280)<750 && std::hypot(here.x-38912,here.z-48720)<8600){
            const auto stage=cinema_cue();
            const int ms=stage?line_clock(GetTickCount64()):0;
            const bool ink=stage && stage->body=="ink";
            float hold=0;
            if(stage){
                if(stage->body=="phone" || ink)hold=1;
                if(stage->body=="lift")hold=acting::ease((ms-stage->duration+1110)/1030.f);
                if(stage->body=="hook")hold=acting::ease((1110-ms)/1030.f);
            }
            auto actor=tr1::lara_item();
            const float rad=at<int16_t>(actor,tr1::ITEM_ROT_Y)*3.14159265f/32768.f;
            street::V feet{float(at<int32_t>(actor,tr1::ITEM_POS_X)),float(at<int32_t>(actor,tr1::ITEM_POS_Y)),
                           float(at<int32_t>(actor,tr1::ITEM_POS_Z))};
            street::V offset{};
            const bool fitted=hold>0 && dressing::wristOffset(actor,rad,offset);
            scene.writingDesk(dressing::phone,hold,feet,rad,ink,shot_clock(ms),fitted?&offset:nullptr);
        }
        if(std::hypot(here.x+2560,here.z-174*1024)<12900){
            int video=-1;
            const auto c=cinema_cue();
            if(c && c->glass=="video"){
                video=(std::min)(41,line_clock(GetTickCount64())*15/1000);
            }else if(!c && g_scene.on && g_scene.line==0 && g_script.talks[g_scene.talk].id=="hill_call"){
                const int dt=(std::max)(0,g_scene.dub_ms-110);
                if(dt<2850)video=dt*15/1000;
            }
            scene.lounge(video);
            float slide=props::saloonReady() || w.seen("appointment") ? 1.f : 0.f;
            if(!props::saloonReady() && g_scene.on && g_script.talks[g_scene.talk].id=="appointment"){
                int k=g_script.npc_index("landlord");
                if(k>=0 && g_npc[k].item>=0 && g_npc[k].gesture>=0){
                    auto it=item_at(g_npc[k].item);
                    float t=float(at<int16_t>(it,tr1::ITEM_FRAME)-23)/29.f;
                    t=std::fmax(0.f,std::fmin(1.f,t));
                    slide=t*t*(3-2*t);
                }
            }
            scene.counter(slide,w.seen("hill_call") && !w.flag("briefed"),w.flag("prologue") && !w.flag("briefed"));
            if(c && c->body=="cheque")scene.cheque(.36f*shot_clock(line_clock(GetTickCount64())));
            else if(c && c->slate>=24 && c->slate<=31)scene.cheque(3000.f);
            else if(!c && g_scene.on && g_script.talks[g_scene.talk].id=="hill_call" && g_scene.line>=1 &&
               poses::bank().find(0,"inn.cheque"))
                scene.cheque(g_scene.line==1?float(line_clock(GetTickCount64())):3000.f);
        }
        if(!w.flag("tr1_complete") && std::hypot(here.x-153600,here.z-36864)<12500)scene.works(153600,36864);
    }
    dressing::update(scene);
    props::channel().publish(scene);
    if(d.market.active)advance(d.market,true);
    if(d.phone.active)advance(d.phone,false);
}
} // namespace jobs
