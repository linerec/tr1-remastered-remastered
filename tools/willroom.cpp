// Offline: cl /O2 /std:c++17 /EHsc /MT tools\willroom.cpp
// willroom tools/willroom.txt. Real choices, steps and director. A small
// street stands in for the walkers. stroll checks the actual feet and ground.
#include "../src/city_will.cpp"
#include <chrono>
#include <fstream>
#include <sstream>

namespace trmod {
namespace room {
using namespace minds::in;
constexpr float m=434;
constexpr int count=40;
int slots[count],many=8,warm=19,affection=24;
walkers::Walker folk[count];
Person people[count];
Tie friends[count][2];
traffic::Net net;
traffic::Place places[12];
traffic::Way way;
minds::State feeling;
int failures=0, paid=0,healed=0,given=0,completed=0,refused=0,walked=0,barred=0;
void check(bool ok,const char* msg) {
    if(!ok) {
        ++failures;
        if(failures<=20 || failures%500==0)std::printf("FAIL %s (total %d)\n",msg,failures);
    }
}
}
// Record the BODY/BRAWL requests independently of the temporary DLL stub.
// In particular a pose must never be requested first and checked later.
namespace fight {
float heat=0;
const char* clip="";
int consent=0;
void provoke(uint32_t c,Rude how,float strength) {
    room::check(room::people[c].age>=18,"provoked minor");
    room::check(how==Insulted || how==Mocked || how==Threatened,"wrong provocation");
    heat=(std::min)(1.f,heat+(how==Threatened?.6f:.32f)*strength);
}
float temper(uint32_t) {return heat;}
bool fond(uint32_t c,int step) {
    room::check(room::people[c].age>=18,"minor offered affection");
    consent=step;
    return step>=1 && step<=6 && heat<.1f;
}
bool does(uint32_t c,const char* name,float,bool) {
    auto& w=room::folk[c];
    room::check(room::people[c].age>=18,"clip for minor");
    clip=name;
    if(!std::strcmp(name,"embrace") || !std::strcmp(name,"cheek") ||
       !std::strcmp(name,"slap") || !std::strcmp(name,"shove") || !std::strcmp(name,"guard")) {
        auto& h=minds::in::g.now;
        float dx=w.now.x-h.x,dz=w.now.z-h.z,d=std::hypot(dx,dz);
        room::check(d<=.85f*room::m && w.doing==walkers::Stand && !w.speed &&
                    h.vx==0 && h.vz==0 && dx*std::sin(h.yaw)+dz*std::cos(h.yaw)>.86f*d &&
                    dx*std::sin(w.now.yaw)+dz*std::cos(w.now.yaw)<-.86f*d,"unsafe contact");
    }
    return true;
}
float clip_time(uint32_t,const char** name) {*name=clip;return 0;}
}
namespace citizens {std::wstring Citizens::name(uint32_t,bool) const {return L"Pat";}}
namespace traffic {
int Net::lies(float x,float z) const {return std::abs(x)>32*434 || std::abs(z)>32*434?16:z<-13*434?8:0;}
}
namespace focus {
Stage& town() {static Stage t;return t;}
Crowd* Stage::member(uint32_t,int&){return nullptr;}
bool Crowd::is(const char*) const{return false;}
const char* name(Role){return "helper";}
}
namespace minds {
using namespace room;
namespace in {
Tables g;
Person person(uint32_t c){return people[c];}
int ties(uint32_t c,const Tie** t){*t=friends[c];return 2;}
int trade(int i){return i==1?6:0;}
bool available(int i){return i>=0 && i<count;}
int card_value(int i,int k) {
    auto& p=people[i];
    if(k==57)return 524288|((folk[i].extra&walkers::Umbrella)?256:0)|((folk[i].extra&walkers::Bag)?512:0);
    if(k==61)return 1<<folk[i].purpose;
    if(k==29)return 12;
    if(k==30)return warm;
    if(k==31)return int(g.now.rain*100);
    if(k==34)return int(g.now.wind*100);
    if(k>=18 && k<=27)return (&p.agg)[k-18];
    return 70;
}
int around(int i,float reach,bool (*accept)(int,void*),void* data){
    int best=-1;auto& p=folk[i].now;
    for(unsigned j=0;j<net.places.n;++j) {
        float d=std::hypot(places[j].x-p.x,places[j].z-p.z)/m;
        if(d<reach && accept(j,data)){reach=d;best=j;}
    }
    return best;
}
uint8_t event_size(uint8_t){return 40;}
uint8_t group_of(uint8_t){return 4;}
void wake_will(int){}
const int* nearby(int& n){n=many;return slots;}
void pass_word(uint32_t,uint32_t,uint32_t,int,int){}
void ease_need(uint32_t,double,uint8_t,int8_t,uint8_t,int8_t){}
}
const walkers::Walker& body(int i){return folk[i];}
int slot_of(uint32_t c){return c<count?int(c):-1;}
int first_indoor(){return count;}
bool indoors(int){return false;}
Bond bond(uint32_t){Bond b{};b.debt=15;b.liking=int8_t(affection);return b;}
const State* seen(int){return &feeling;}
void talked(uint32_t,double,const Talk&){}
void deed(const Deed&){}
bool deed_of(uint32_t,Deed&){return false;}
void cover(uint32_t){}
bool where_is(int at,float& x,float& z){
    if(at<0)return false;
    auto n=at_number(at);
    if(at&kDutyAt)return will::point(at,x,z);
    if(at&kPlaceAt){x=places[n].x;z=places[n].z;}
    else if(at&kSlotAt){x=folk[n].now.x;z=folk[n].now.z;}
    else if(at&kLaraAt){x=in::g.now.x;z=in::g.now.z;}
    else return false;
    return true;
}
}
namespace room {
using namespace will;
bool receive(const Effect& e){paid+=e.pounds;healed+=e.heal;++given;return true;}
void street(int id){
    fight::heat=0;fight::clip="";fight::consent=0;
    will::reset();gifts()={};g.on=true;g.world.net=&net;g.n=count;g.now={};g.now.minute=720;g.now.seconds=10;
    uint8_t kinds[]={traffic::Cafe,traffic::Shop,traffic::Bench,traffic::Phone,traffic::Monument,traffic::Stall,traffic::BusStop,traffic::Quay};
    net.places={places,8};net.ways={&way,1};
    for(int j=0;j<8;++j) {places[j].kind=kinds[j];places[j].x=(j%4-2)*m;places[j].z=(4+j/4)*m;}
    for(int i=0;i<count;++i){
        slots[i]=i;
        auto& w=folk[i];w={};w.id=i;w.doing=walkers::Stand;w.with=-1;
        w.now.x=(1+i%5)*m;w.now.z=-(i/5)*m;
        w.extra=walkers::Tourist;
        if(id==W_share_chips || id==W_want_a_hand)w.extra|=walkers::Bag;
        if(id==W_hold_umbrella || id==W_lend_umbrella || id==W_hold_the_umbrella_for)w.extra|=walkers::Umbrella;
        w.purpose=walkers::ToWork;
        auto& p=people[i];p={};p.age=i==3?9:i==4?72:34;p.flags=HasDog;
        if(i==1)p.flags|=Police;
        if(i==2)w.act=city::ActBusk;
        std::memset(&p.agg,74,10);
        friends[i][0]={uint16_t((i+1)%count),TFriend,72};
        friends[i][1]={3,TChild,85};
    }
    auto& a=kWill[id];people[0].age=a.who&1?32:a.who&8?69:a.who&2?16:10;
    if(id>=W_turn_and_go) {
        g.now.yaw=1.57079633f;
        folk[0].now.yaw=-g.now.yaw;
    }
    if(id==W_wants_to_and_does_not)people[0].cou=33;
    if(id==W_sell_her_a_ticket)folk[0].act=city::ActCounter;
    if(id==W_hold_the_umbrella_for)folk[1].extra&=~walkers::Umbrella;
    if(id==W_play_for_her)folk[0].act=city::ActBusk;
    if(id==W_make_room || id==W_give_up_the_seat)folk[0].doing=walkers::Sit;
    affection=id==W_walk_off_hurt?1:24;
    warm=id==W_cover_him || id==W_coat_round_her?5:19;
    g.now.rain=id==W_sit_with_her || id==W_fetch_ice?0.f:.65f;
    g.now.wind=.7f;
    context({true,true,true,true,true,true,2,-1},receive);
}
void advance(int i,float dt,bool block=false){
    auto& w=folk[i];
    minds::Move v{};
    if(!will::move(i,v))return;
    w.arrived=w.barred=false;
    if(v.act!=city::ActWalk && v.act!=minds::kActInside){w.hid=false;return;}
    if(block){w.barred=true;return;}
    float x=0,z=0;
    if(v.at==minds::kBackAt){x=w.now.x;z=-6*m;}
    else if(!minds::where_is(v.at&~minds::kOffAt,x,z)){check(false,"missing point");return;}
    float dx=x-w.now.x,dz=z-w.now.z,d=std::hypot(dx,dz);
    const bool off=(v.at&minds::kOffAt)!=0,away=off && v.off>0;
    float reach=(off?std::abs(v.off):minds::at_place(v.at)?.23f:v.reach)*m;
    if(away && d==0){dx=1;d=1;}
    float left=away?reach-d:d-reach;
    w.hid=false;
    if(left<=1) {
        w.arrived=true;
        w.hid=v.act==minds::kActInside;
        if(v.as==city::ActSit){w.doing=walkers::Sit;w.place=int16_t(minds::at_number(v.at));}
        return;
    }
    float walk=(std::min)(left,dt*(v.pace?v.pace:1.55f)*m);
    const float scale=(away?-walk:walk)/d;
    x=w.now.x+dx*scale;z=w.now.z+dz*scale;
    if(net.lies(x,z)&24){w.barred=true;return;}
    check(std::hypot(x-w.now.x,z-w.now.z)<=3.3f*m*dt+1,"popped");
    w.now.x=x;w.now.z=z;
    if(people[i].age<18)check(!w.hid && v.at!=minds::kBackAt && !(at_slot(v.at) && (v.at&minds::kOffAt)),"child escort");
}
When first(const Will& a){return When(a.when&-a.when);}
void warning(int id) {
    if(!quarrel(id))return;
    if(hands(id)) {
        check(insult(0,L"Get lost!") && begin(0,"in_her_face","",Weights),"prior warning");
        for(int k=0;k<24 && will::busy(0);++k) {g.now.seconds+=.25;advance(0,.25f);}
        check(state(0).end==Done,"warning finished");
        fight::clip="";
    }
    check(insult(0,id==W_start_a_fight?L"I'll hurt you!":L"Idiot!"),"provocation heard");
}
void example(int id,End expected) {
    street(id);
    warning(id);
    auto& a=kWill[id];
    EventAt e;e.hers=true;e.subject=1;e.x=4*m;e.z=2*m;e.group=4;
    for(int j=0;j<a.tests.n;++j) {
        auto& t=kTest[a.tests.first+j];
        if(t.key==C_event){e.group=0;while(!(t.n&(1LL<<e.group)))++e.group;}
        if(t.key==C_down)e.down=true;
    }
    if(!begin(0,a.name,"",Weights,first(a),e)){check(false,a.name);return;}
    check(!begin(0,a.name,"",Model,first(a),e),"second will");
    int before=given,along=0;
    bool withdrew=false;
    for(int tick=0;tick<800 && will::busy(0);++tick){
        g.now.seconds+=.25;
        if(expected==Walked && tick>(id>=W_turn_and_go?2:10))g.now.x=-12*m;
        if(stroll(id) && will::find(0)->joinedWalk) {
            g.now.vx=1.2f*m;g.now.x+=g.now.vx*.25f;
            if(++along>12)posture(false,true,false);
        }
        if(will::state(0).waiting){
            check(*row(0,true,false) && *row(0,false,true),"rows");
            answer(0,expected!=will::Refused);
        }
        will::step();
        float x=g.now.x,z=g.now.z,yaw=g.now.yaw;
        for(int j=0;j<many;++j)if(will::busy(j))advance(j,.25f,expected==Barred);
        check(g.now.x==x && g.now.z==z && g.now.yaw==yaw,"moved Lara");
        if(will::state(0).withdrawing && *will::line(0,false) && *will::line(0,true))withdrew=true;
    }
    char result[96];did(0,result,sizeof result);
    std::printf("%s  %.2fs\n",result,g.now.seconds-10);
    check(will::state(0).end==expected,a.name);
    if(expected!=Done)check(given==before,"gave despite failure");
    if(id>=W_turn_and_go) {
        if(expected!=Done) {
            check(withdrew,"no withdrawal line");
            check(!*fight::clip || !std::strcmp(fight::clip,"hands_up") || !std::strcmp(fight::clip,"in_face"),"contact after no");
        } else {
            static const char* const want[]={"","in_face","shove","slap","guard","hands_up","","bashful","flower",
                                             "arm_in_arm","embrace","cheek","hand_in_hand"};
            check(!std::strcmp(fight::clip,want[id-W_turn_and_go]),"clip");
            if(fond_choice(id))check(fight::consent==id-W_blush+1,"fond step");
            if(stroll(id))check(along>12 && folk[0].now.x>3*m,"did not walk beside her");
        }
    }
    if(will::state(0).end==Done)++completed;
    else if(will::state(0).end==will::Refused)++refused;
    else if(will::state(0).end==Walked)++walked;
    else if(will::state(0).end==Barred)++barred;
}
void personal() {
    for(int id=W_turn_and_go;id<=W_stroll_hand_in_hand;++id) {
        example(id,Walked);
        for(int age:{9,17}) {
            street(id);
            warning(id);
            people[0].age=uint8_t(age);
            check(!begin(0,kWill[id].name,"",Model),"minor accepted");
            check(!insult(0,L"Idiot!"),"minor provoked");
            Choice a[16];
            for(int j=0,n=can(0,will::Talk,a);j<n;++j)check(number(a[j].name)<W_turn_and_go,"minor offered");
        }
    }
    std::puts("13 walk-offs, 13 refusals at each age 9 and 17");
    for(int kind=0;kind<3;++kind) {
        street(W_in_her_face);
        auto& p=people[0];p.cou=kind?85:16;p.agg=kind==2?90:30;p.pri=kind==1?94:45;
        std::printf("%s",kind==0?"timid":kind==1?"proud":"hot");
        check(!insult(0,L"A stupidly long walk."),"word boundary");
        for(int n=0;n<3;++n) {
            folk[0].now.x=m;folk[0].now.z=0;
            check(insult(0,n==1?L"\ubc14\ubcf4!":L"You IDIOT!"),"rude");
            if(!n)check(!begin(0,"shove_her","",Model),"first insult shove");
            check(retort(0),"heard no answer");
            auto id=number(state(0).name);
            std::printf(" %s",state(0).name);
            if(!n)check(!hands(id),"first insult fight");
            if(!kind)check(id==W_back_off || id==W_turn_and_go,"timid");
            if(kind==1)check(id==W_in_her_face,"proud");
            if(kind==2)check(!n?id==W_in_her_face:n==1?id==W_shove_her || id==W_slap_her:id==W_start_a_fight,"hot");
            for(int k=0;k<60 && will::busy(0);++k) {g.now.seconds+=.25;advance(0,.25f);}
            check(state(0).end==Done,"reply not finished");
        }
        std::puts("");
    }
    for(int id:{W_shove_her,W_slap_her,W_hug_her,W_kiss_her_cheek}) {
        for(int condition=0;condition<4;++condition) {
            street(id);warning(id);
            check(begin(0,kWill[id].name,"",Model),"contact test");
            if(condition==0)g.now.yaw=0;
            if(condition==1)folk[0].now.yaw=0;
            if(condition==2)g.now.vx=m;
            if(condition==3)folk[0].speed=m;
            for(int k=0;k<60 && will::busy(0);++k) {
                g.now.seconds+=.25;
                if(state(0).waiting)answer(0,true);
                advance(0,.25f);
            }
            check(state(0).end==Barred && !*fight::clip,"facing or motion");
        }
    }
    for(int id:{W_take_her_arm,W_stroll_hand_in_hand})for(int cause=0;cause<3;++cause) {
        street(id);
        check(begin(0,kWill[id].name,"",Model),"paired walk");
        for(int k=0;k<60 && will::busy(0) && !will::find(0)->joinedWalk;++k) {
            g.now.seconds+=.25;
            if(state(0).waiting)answer(0,true);
            advance(0,.25f);
        }
        check(will::busy(0) && will::find(0)->joinedWalk,"never reached her side");
        if(cause==0)posture(false,false,true);
        if(cause==1)g.now.armed=true;
        if(cause==2)g.now.x=-5*m;
        for(int k=0;k<14 && will::busy(0);++k) {g.now.seconds+=.25;will::step();advance(0,.25f);}
        check(!will::busy(0) && state(0).end==(cause==0?Done:cause==1?Interrupted:Walked),"did not release");
    }
    std::puts("16 facing/motion checks, 6 climb/gun/distance exits");
}
void soak(int minutes) {
    street(W_walk_with);
    traffic::Dice rng;
    int own=0,mute=0,towns[2]={},frames[2]={},peak=0,decisions=0;
    double latest[W_count]={},lastStart=-1e5;
    double stopped[count]={};
    double cost=0;
    for(int minute=0;minute<minutes;++minute) {
        int busyStreet=rng.below(5)!=0;many=busyStreet?36:5;
        g.now.wind=rng.unit();g.now.rain=rng.unit();
        Facts f;f.hurt=rng.below(3)==0;f.wet=g.now.rain>.3f;f.lost=rng.below(4)==0;f.stunt=rng.below(3)==0;
        context(f,receive);
        for(int j=0;j<many;++j) {
            if(will::busy(j))continue;
            people[j].age=uint8_t(j==3?9:rng.below(7)==0?17:22+rng.below(60));
            people[j].war=uint8_t(rng.below(90));people[j].cou=uint8_t(rng.below(90));
            if(!will::busy(j)) {
                folk[j].now.x=(rng.unit()-.5f)*m*9;folk[j].now.z=rng.unit()*5*m;
                folk[j].doing=rng.below(7)==0?walkers::Sit:walkers::Stand;
                folk[j].extra=uint8_t(rng.below(32)&~walkers::Child);
                folk[j].with=int16_t(rng.below(3)==0?(j+1)%many:-1);
            }
        }
        auto start=std::chrono::steady_clock::now();
        for(int tick=0;tick<120;++tick) {
            g.now.seconds+=.5;
            will::step();
            int old=cursor;
            will::direct(slots,many,true);
            for(int k=old;k<cursor;++k) {
                auto& r=recent[k%256];
                if(r.when!=Own)continue;
                check(r.at-lastStart>=120,"early approach");
                check(!latest[r.id] || r.at-latest[r.id]>=600,"same approach twice");
                lastStart=latest[r.id]=r.at;++own;
                if(auto p=will::find(r.c);p && p->quiet)++mute;
            }
            int n=0,town=0,approach=0;bool used[count]={};
            for(auto& r:runs) if(r.c!=minds::kNobody){
                check(!used[r.c],"duplicate actor");used[r.c]=true;
                if(r.guest!=minds::kNobody){check(!used[r.guest] && people[r.guest].age>=18,"invalid guest");used[r.guest]=true;}
                ++n;town+=r.s.when==Town;approach+=r.s.when==Own;
            }
            check(approach<=1 && n<=6,"cap");peak=(std::max)(peak,n);
            towns[busyStreet]+=town;++frames[busyStreet];
            for(int j=0;j<count;++j)if(used[j]) {
                auto s=will::state(j);
                if(s.waiting)answer(j,rng.below(3)!=0);
                auto p=folk[j].now;
                advance(j,.5f,rng.below(400)==0);
                auto& q=folk[j].now;
                check(!(net.lies(q.x,q.z)&24),"wall or road");
                if(s.step!=will::state(j).step || p.x!=q.x || p.z!=q.z || !will::busy(j)) stopped[j]=0;
                else stopped[j]+=.5;
                check(stopped[j]<=30,"stuck");
                ++decisions;
            } else stopped[j]=0;
        }
        cost+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    }
    std::printf("%d random minutes, %d decisions, peak %d, %d approaches (%d silent), %.2fs apart, town quiet %.2f busy %.2f, %.5f ms/half-second sample\n",
        minutes,decisions,peak,own,mute,minutes*60./(own?own:1),double(towns[0])/frames[0],double(towns[1])/frames[1],cost/(minutes*120));
    if(frames[0])check(towns[0]<frames[0]*1.5,"quiet street");
    if(frames[1])check(towns[1]>=frames[1]*2 && towns[1]<=frames[1]*3,"busy street");
    check(own>=minutes/3 && own<=minutes/2,"own rate");
}
}
}
int main(int argc,char** argv) {
    using namespace trmod;
    using namespace room;
    std::ifstream file(argc>1?argv[1]:"tools/willroom.txt");
    std::string line;
    while(std::getline(file,line)){
        std::istringstream in(line);std::string command,name;
        if(!(in>>command) || command[0]=='#')continue;
        if(command=="all")for(int j=0;j<W_count;++j)example(j,Done);
        else if(command=="refuse")for(int j=0;j<W_count;++j){if(kWill[j].yes.n)example(j,will::Refused);}
        else if(command=="personal")personal();
        else if(command=="minutes"){int n=0;in>>n;soak(n);}
        else {
            in>>name;int j=number(name.c_str());
            if(j<0)check(false,"unknown will");
            else example(j,command=="walk"?Walked:command=="bar"?Barred:Done);
        }
    }
    std::printf("done %d/%d, refused %d, walked %d, barred %d, %d transfers, %d pounds, %d healing, %d failures\n",
        completed,W_count,refused,walked,barred,given,paid,healed,failures);
    return failures || completed==0;
}
