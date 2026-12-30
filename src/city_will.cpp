// A choice is a short programme. Only the walkers move a body. Recheck the
// identity of every visitor (a slot can be somebody else's on the next step).
#include "city_will.h"
#include "city_fight.h"
#include "city_mind_in.h"
#include "city_people.h"
#include "city_focus.h"
#include "city_dialogue.h"
#include "city_world.h"
#include <cwchar>
#include <cstdio>
#include <cstring>

namespace trmod {
namespace minds { namespace in {
uint8_t event_size(uint8_t);
int card_value(int,int);
int around(int,float,bool (*)(int,void*),void*);
void wake_will(int);
bool available(int);
const int* nearby(int&);
} }
namespace will {
using namespace minds;
using namespace minds::in;
using namespace city;
namespace {
constexpr float M=434;
struct Test { int key,op; int64_t n; };
struct Step { int op,arg; float n; };
struct Line { const wchar_t *en,*ko; };
struct Span { int first,n; };
struct Marks { int8_t trust,liking,respect,fear,debt,mood,heal; uint8_t deed; };
struct Will { const char* name; int when,who,jobs,weight,rest; Span tests,steps,otherwise,a,b,yes,no; Marks marks; };
#include "city_wills.inl"
constexpr const char* items[]={"","tea","chips","ice","bandage","umbrella","coat","map","note","flower","keepsake","photograph"};
struct Run {
    State s;
    uint32_t c=kNobody, guest=kNobody;
    int id=0, i=-1, reply=0, focus=-1;
    EventAt e;
    Choice pick;
    End failed=Idle;
    float x=0,z=0, lastX=0,lastZ=0, askX=0,askZ=0;
    double since=-1, progress=0, wait=-1, last=0, inside=-1, issue=0;
    bool quiet=false, handed=false, heard=false;
    float fixedX=0,fixedZ=0, herX=0,herZ=0;
    bool joinedWalk=false;
    fight::Rude cause=fight::Insulted;
    wchar_t comment[96]{};
    const Line* said=nullptr;
    double until=0;
};
Run runs[6];
struct Incident {
    dialogue::Scene ask{};
    double since=-1e6;
    int group=0;
    EventAt e;
    bool pending=false;
} incident;
unsigned serial=0;
struct Dealt {int number=0;uint32_t tried=0,acted=0;bool asked=false;};
Dealt dealt[focus::places];
struct Recent { uint32_t c; int id; double at; float x,z; When when; };
Recent recent[256];
int cursor=0;
struct Last { uint32_t c=kNobody; State s; };
Last last[32];
unsigned finished=0;
Facts facts;
bool standing=true,running=false,climbing=false;
struct Reply {
    uint32_t c=kNobody;
    fight::Rude how=fight::Insulted;
    bool warned=false;
    float x=0,z=0;
} rebuke;
bool quarrel(int id) {return id>=W_turn_and_go && id<=W_call_a_constable;}
bool fond_choice(int id) {return id>=W_blush && id<=W_stroll_hand_in_hand;}
bool hands(int id) {return id==W_shove_her || id==W_slap_her || id==W_start_a_fight;}
bool stroll(int id) {return id==W_take_her_arm || id==W_stroll_hand_in_hand;}
double nextOwn=0, nextStreet=0, stuntUntil=0, lostUntil=0, sampleAt=0;
struct Footprint {float x,z;};
Footprint tracks[12];
unsigned track=0, ownCount=0, streetIndex=0;
bool silent=false;
Give give_=nullptr;
double now() { return g.now.seconds; }
float dist(float x,float z,float a,float b) { return std::hypot(x-a,z-b)/M; }
float far(int i,float x,float z) {
    auto& p=body(i).now;
    return dist(p.x,p.z,x,z);
}
float gap(int i) { return far(i,g.now.x,g.now.z); }
bool child(int i) { return (body(i).extra&walkers::Child) || person(body(i).id).age<18; }
Run* find(uint32_t c) {
    if(c!=kNobody) for(auto& r:runs) if(r.c==c || r.guest==c) return &r;
    return nullptr;
}
int number(const char* name) {
    if(name && *name) for(int j=0;j<W_count;++j) if(!std::strcmp(name,kWill[j].name)) return j;
    return -1;
}
bool valid(int i) {
    if(!g.on || !available(i) || i>=first_indoor() || g.now.armed || g.now.riding || g.now.room>=0) return false;
    const auto& w=body(i);
    int hour=int(g.now.minute/60)%24;
    return !on_duty(w.id) && w.doing!=walkers::Lie && w.doing!=walkers::Board && w.doing!=walkers::Cower &&
        (w.doing!=walkers::Away || w.hid) && (!child(i) || (hour>=6 && hour<21));
}
int trade_of(uint32_t c) {
    const auto p=person(c);
    int job=(p.flags&Police?Job_constable:0)|(p.flags&Medic?Job_nurse:0);
    auto s=g.world.book?g.world.book->ways(c):"";
    static const char* const names[]={"nurse","doctor","constable","busker","docker","sailor","soldier","publican","fireman","keeper","sweeper","vicar"};
    for(int k=0;k<12;++k) if(std::strstr(s,names[k])) job|=1<<k;
    return job;
}
struct Search {int i,kind,place;};
bool matches(int j,void* data) {
    using namespace traffic;
    auto& q=*static_cast<Search*>(data);
    auto& p=g.world.net->places[j];
    if(p.way>=g.world.net->ways.n || (q.place>=0 && q.place!=j)) return false;
    switch(q.kind) {
    case T_bench: case T_phone: {
        if(p.kind!=(q.kind==T_bench?Bench:Phone)) return false;
        int n;auto a=nearby(n);
        for(int k=0;k<n;++k) if(a[k]!=q.i && available(a[k]) && far(a[k],p.x,p.z)<1.1f) return false;
        for(auto& r:runs) if(r.c!=kNobody && r.pick.place==j) return false;
        return true;
    }
    case T_shop:return p.kind==Shop;
    case T_stall:return p.kind==Stall;
    case T_cafe:return p.kind==Cafe || (p.kind==Shop && trade(j)==5);
    case T_pub:return p.kind==Pub;
    case T_kiosk:return (p.kind==Shop || p.kind==Stall || p.kind==Cafe) && trade(j)==6;
    case T_shelter:return p.kind==Station || p.kind==Hall || p.kind==Shop || p.kind==Cafe || p.kind==Pub;
    case T_rail:case T_sea:return p.kind==Quay;
    case T_stop:return p.kind==BusStop;
    case T_church:return p.kind==Church;
    case T_door:return p.kind<=Hall;
    case T_spot:return p.kind==Monument || p.kind==Post || p.kind==traffic::News || p.kind==Phone;
    default:return p.kind==Monument || p.kind==Church || p.kind==Hall || p.kind==Station || p.kind==Quay ||
        (p.kind<=Hall && g.world.book && *g.world.book->place_name(j));
    }
}
int relation(uint32_t c,uint32_t other) {
    const Tie* t=nullptr;
    for(int k=0,n=ties(c,&t);k<n;++k) if(t[k].who==other)
        return t[k].kind==TChild?3:t[k].kind<=TKin?2:t[k].kind==TFriend || t[k].close>=45?1:0;
    return 0;
}
uint32_t nearest(int i,int kind,float reach,int id) {
    auto& w=body(i);
    int n;auto a=nearby(n);
    uint32_t who=kNobody;
    for(int k=0;k<n;++k) {
        int j=a[k];
        if(j==i || !available(j) || indoors(j)) continue;
        auto& v=body(j);
        if(v.doing==walkers::Away || v.doing==walkers::Lie || v.doing==walkers::Run || find(v.id)) continue;
        float d=far(j,w.now.x,w.now.z);
        if(d>=reach) continue;
        if(kind==T_family) {
            if(relation(w.id,v.id)!=3 || !child(j)) continue;
        } else if(child(j)) continue;
        if(kind==T_friend && !relation(w.id,v.id)) continue;
        if(kind==T_busker && v.act!=ActBusk && v.act!=ActGuitar && v.act!=ActFiddle && v.act!=ActAccordion) continue;
        if(kind==T_constable && !(person(v.id).flags&Police)) continue;
        if(kind==T_doctor && !(person(v.id).flags&Medic)) continue;
        if((id==W_give_up_the_seat || id==W_across_the_road) && person(v.id).age<65) continue;
        if(id==W_hold_the_umbrella_for && (v.extra&walkers::Umbrella)) continue;
        who=v.id;reach=d;
    }
    return who;
}
bool target(Choice& q,int i,int id,int kind,float reach,int place) {
    if(kind==T_busker || kind>=T_friend && kind<=T_doctor) {
        q.other=nearest(i,kind,reach,id);
        return q.other!=kNobody;
    }
    Search test{i,kind,place};
    if(kind==T_view && place<0 && facts.place>=0 && unsigned(facts.place)<g.world.net->places.n) {
        auto& p=g.world.net->places[facts.place];
        if(matches(facts.place,&test) && far(i,p.x,p.z)<reach) {q.place=facts.place;return true;}
    }
    q.place=around(i,reach,matches,&test);
    return q.place>=0;
}
int extra(int key,int i,const Bond& b,const EventAt& e) {
    auto& w=body(i);
    switch(key) {
    case C_event:return 1<<e.group;
    case C_wet:return facts.wet;
    case C_hurt:return facts.hurt;
    case C_lost:return facts.lost;
    case C_loaded:return g.now.armed;
    case C_stunt:return facts.stunt;
    case C_hers:return e.hers;
    case C_mine:return e.subject==w.id || e.owner==w.id;
    case C_down:return e.down;
    case C_sit:return w.doing==walkers::Sit;
    case C_camera:return w.extra&walkers::Tourist || w.act==ActPhoto || w.act==ActCamera;
    case C_warm:return card_value(i,30)>=16;
    case C_cold:return card_value(i,30)<10;
    case C_hours:return int(g.now.minute/60)%24;
    case C_ease:return facts.ease;
    case C_temper:return int(fight::temper(w.id)*100+.5f);
    case C_bond:return b.liking;
    case C_debt:return b.debt;
    case C_hurry:return w.doing==walkers::Hurry?75:w.doing==walkers::Run?100:10;
    case C_dog_lost:return facts.dog && (person(w.id).flags&HasDog);
    default:return card_value(i,key);
    }
}
bool with_child(int i) {
    if(child(i))return false;
    int n;
    const int* a=nearby(n);
    for(int k=0;k<n;++k)
        if(available(a[k]) && body(a[k]).with==i && child(a[k]))return true;
    return false;
}
bool clear_hands(const walkers::Walker& w) {
    return !(w.extra&(walkers::Bag|walkers::Umbrella));
}
bool on_pavement(float x,float z,float a,float b) {
    int n=1+int(dist(x,z,a,b)*2);
    for(int k=1;k<=n;++k) {
        float f=float(k)/n;
        int land=g.world.net->lies(x+(a-x)*f,z+(b-z)*f);
        if(land<0 || (land&24))return false;
    }
    return true;
}
bool fits(Choice& q,int id,int i,When when,EventAt e,int place,const Bond& b,int jobs) {
    auto& a=kWill[id];
    const auto& w=body(i);
    const auto p=person(w.id);
    bool young=child(i);
    int age=young?(p.age<13 || (w.extra&walkers::Child)?4:2):p.age>=65?8:1;
    if(!(a.when&when) || !(a.who&age)) return false;
    if(when==Talk && quarrel(id)!=(rebuke.c==w.id))return false;
    if(quarrel(id) || fond_choice(id)) {
        if(young || w.hid || gap(i)>3 || climbing || running)return false;
        if(hands(id) && (!rebuke.warned || p.cou<38 || p.agg<60))return false;
        if((hands(id) || id==W_in_her_face) && p.cou<35)return false;
        if((hands(id) || (fond_choice(id) && id!=W_blush)) &&
           (w.doing==walkers::Sit || !clear_hands(w)))return false;
        if(fond_choice(id) && !fight::fond(w.id,id-W_blush+1))return false;
    }
    // Do not cast a shopper whose carrying pose would mask the gesture.
    if(!clear_hands(w) && (id==W_act_it_out || id==W_teach_her || id==W_swap_stories ||
       id==W_copy_her || id==W_cheer_it || id==W_ball_to_her || id==W_bet_she_cant)) return false;
    if(((young && w.with>=0) || with_child(i)) && id!=W_shield_the_child && id!=W_cheer_it && id!=W_tell_a_joke && id!=W_act_it_out && id!=W_make_room) return false;
    if(young && (gap(i)>5 || e.down || id==W_take_her_there || id==W_take_her_to_him || id==W_walk_with ||
        id==W_hold_umbrella || id==W_fetch_constable || id==W_after_the_thief || id==W_you_dropped_this)) return false;
    if(young && (id==W_turn_back_again || id==W_ask_her_why || id==W_seen_my_dog))return false;
    if((id==W_coat_round_her || id==W_lend_umbrella) && gifts().loan) return false;
    if(id==W_you_dropped_this && !facts.dropped) return false;
    if(when==Event && e.role) {
        if(e.down && (id==W_tend_him || id==W_lend_a_hand)) return false; // FEEL: focus owns contact with the moving patient
        if(e.role==focus::Caller && id!=W_ring_for_help) return false;
        if(e.down && (e.role==focus::Helper || e.role==focus::Kin || e.role==focus::Second) &&
           id!=W_cover_him && id!=W_tend_him && id!=W_bring_water && id!=W_lend_a_hand) return false;
        if(e.role!=focus::Caller && id==W_ring_for_help) return false;
        if((id==W_ask_her_why || id==W_tell_her_off || id==W_thank_her) && gap(i)>8) return false;
        if(id==W_warn_her && e.group!=10) return false;
        if(e.down && (id==W_film_it || id==W_laugh_at_it || id==W_cheer_it)) return false;
    }
    if(id==W_play_for_her && !(jobs&Job_busker) && w.act!=ActBusk) return false;
    if(when==Own) {
        if(id==W_want_a_hand && !(w.extra&walkers::Bag) && w.purpose!=walkers::ToWork) return false;
        if(id==W_ball_to_her && !facts.stunt) return false;
        if(id==W_warn_her && !facts.lost && !facts.wet) return false;
        if((id==W_take_her_there || id==W_show_spot) && !facts.lost) return false;
        if((id==W_copy_her || id==W_race_her || id==W_ask_for_a_trick || id==W_bet_she_cant) && !facts.stunt) return false;
        if((id==W_fetch_ice || id==W_fetch_tea || id==W_flower_for_her || id==W_give_her_a_find) && !facts.wet && !facts.hurt && !facts.stunt) return false;
        if((id==W_wants_to_and_does_not || id==W_take_her_picture || id==W_picture_together) && !facts.stunt && w.with<0) return false;
        if(id==W_sell_her_a_ticket && !(jobs&a.jobs) && !(w.act==ActCounter && w.purpose==walkers::ToWork)) return false;
    }
    float weight=float(a.weight);
    for(int j=0;j<(std::min)(256,cursor);++j) {
        auto& v=recent[j];if(v.id!=id)continue;
        double ago=now()-v.at;
        if((v.c==w.id && ago<a.rest) || (when==Own && v.when==Own && ago<600)) return false;
        if(ago<600 && dist(v.x,v.z,w.now.x,w.now.z)<45) weight=float(a.weight)*.2f;
    }
    q.name=a.name;
    for(int k=0;k<a.tests.n;++k) {
        auto& t=kTest[a.tests.first+k];
        if(t.key>=C_near || t.key==C_kids) {
            int kind=t.key==C_kids?T_family:t.key-C_near;
            if(!target(q,i,id,kind,float(t.n),place)) return false;
        } else {
            int v=extra(t.key,i,b,e);
            if(!(t.op==0?v<t.n:t.op==1?v>t.n:t.op==2?(v&t.n)!=0:(v&t.n)==0)) return false;
        }
    }
    for(int k=0;k<a.steps.n;++k) {
        auto& s=kStep[a.steps.first+k];
        if(young && (s.op==O_lead || s.op==O_in || s.op==O_beside)) return false;
        if(s.op==O_act || s.op==O_give || !s.arg) continue;
        if(s.arg==T_it && !e.group && !e.deed) return false;
        if(s.arg==T_him && when!=Talk) {
            q.other=e.subject;
            int j=slot_of(q.other);
            if(!available(j) || child(j) || j==i) return false;
        }
        if(s.arg==T_spot && q.place<0 && !target(q,i,id,T_spot,28,place)) return false;
        if((s.op==O_call || s.op==O_tell) && q.other==kNobody && !target(q,i,id,s.arg,35,-1)) return false;
        if(young && (s.op==O_go || s.op==O_run || s.op==O_near || s.op==O_sit)) {
            if(s.arg==T_her && gap(i)>3) return false;
            if(s.arg==T_friend || s.arg==T_him || s.arg==T_passer || s.arg==T_family || s.arg==T_away) return false;
            if(s.arg==T_busker && (q.other==kNobody || far(slot_of(q.other),w.now.x,w.now.z)>3.5f))return false;
            if(q.place>=0) {
                auto& z=g.world.net->places[q.place];
                if(far(i,z.x,z.z)>7 || !on_pavement(w.now.x,w.now.z,z.x,z.z))return false;
            }
        }
    }
    q.kind=a.yes.n?1:a.marks.heal?2:q.other!=kNobody?3:q.place>=0?4:5;
    int feeling=seen(i)?seen(i)->feel[Joy]:0;
    bool cross=id==W_storm_off || id==W_walk_off_hurt || id==W_tell_her_off;
    float fit=.5f+.007f*(cross?p.agg:when==Event?p.cou:p.war)+.004f*(a.a.n?p.tal:p.pat);
    fit*=1.f+.004f*(cross?-b.liking:b.liking)+.003f*feeling;
    if(a.jobs&jobs) fit*=3;
    if(w.with>=0 && q.other!=kNobody) fit*=1.5f;
    if(g.now.rain>.3f && (id==W_hold_umbrella || id==W_out_of_the_rain || id==W_hold_the_umbrella_for)) fit*=2;
    if(when==Event && ((e.role==focus::Helper && (id==W_tend_him || id==W_lend_a_hand)) ||
        (e.role==focus::Caller && id==W_ring_for_help) || (e.role==focus::Shepherd && id==W_shield_the_child))) fit*=5;
    if(quarrel(id)) {
        bool timid=p.cou<35;
        bool hot=p.agg>=60 && p.cou>=38;
        if(id==W_in_her_face)fit*=1.f+p.pri*.05f;
        if(id==W_back_off)fit*=timid?6.f:.15f;
        if(id==W_turn_and_go)fit*=timid?4.f:1.f;
        if(id==W_call_a_constable)fit*=rebuke.how==fight::Threatened?6.f:.4f;
        if(hot && hands(id))fit*=id==W_start_a_fight?40.f:9.f;
    }
    q.weight=weight*fit;
    return true;
}
void label(const Choice& q,char* out,size_t room) {
    *out=0;
    if(q.place>=0 && g.world.book) std::snprintf(out,room,"%s",g.world.book->place_name(q.place));
    else if(q.other!=kNobody && g.world.book) {
        auto s=g.world.book->name(q.other,false);
        size_t n=0;
        for(wchar_t c:s) {if(c==' ' || n+1>=room) break;if(c<128) out[n++]=char(c);}
        out[n]=0;
    }
    out[std::strcspn(out,";|=")]=0;
}
}
void posture(bool still,bool run,bool climb) {standing=still;running=run;climbing=climb;}
void clear_reply() {rebuke={};}
bool insult(uint32_t c,const wchar_t* words) {
    clear_reply();
    int i=slot_of(c);
    if(!words || !valid(i) || child(i))return false;
    auto ascii=[](wchar_t ch){return ch>=L'A' && ch<=L'Z'?ch+32:int(ch);};
    auto letter=[&](wchar_t ch) {
        int x=ascii(ch);
        return (x>='a' && x<='z') || (x>='0' && x<='9') || x=='_';
    };
    for(auto& word:fight::rude_words) {
        bool english=*word.text<128;
        for(const wchar_t* p=words;*p;++p) {
            if(english && p!=words && letter(p[-1]))continue;
            const wchar_t* q=p;
            const wchar_t* r=word.text;
            while(*r && *r!=L'*' && ascii(*r)==ascii(*q)){++r;++q;}
            if(*r!=L'*' && (*r || (english && letter(*q))))continue;
            return affront(c,word.how);
        }
    }
    return false;
}
bool affront(uint32_t c,fight::Rude how) {
    clear_reply();
    int i=slot_of(c);
    if(!valid(i) || child(i))return false;
    stop(c,Interrupted);
    // No private strike count. A prior warning and BRAWL's current
    // temper are both needed before a light insult can lead to hands.
    auto previous=state(c);
    bool warned=quarrel(number(previous.name)) && fight::temper(c)>.05f &&
        (previous.end==Done || (previous.end==Interrupted && previous.step>0));
    rebuke={c,how,warned,g.now.x,g.now.z};
    fight::provoke(c,how,warned?.85f:1.f);
    return true;
}
bool retort(uint32_t c) {
    if(rebuke.c!=c)return false;
    Choice a[16];
    int n=can(c,Talk,a);
    if(!n)return false;
    auto p=person(c);
    // Keep the response in character even on an unlucky draw.
    float best=-1;
    const char* name=nullptr;
    for(int j=0;j<n;++j) {
        int id=number(a[j].name);
        float score=a[j].weight*(.6f+.4f*share(c,uint32_t(now()*7)+id));
        if(p.cou<35 && id==W_call_a_constable && rebuke.how!=fight::Threatened)continue;
        if(score>best){best=score;name=a[j].name;}
    }
    return name && begin(c,name,"",Weights);
}
void observed(bool stunt) { if(stunt) stuntUntil=now()+12; }
void context(Facts f,Give give) {
    facts=f;give_=give;
    facts.stunt|=now()<stuntUntil;facts.lost|=now()<lostUntil;
}
bool busy(uint32_t c) { return find(c)!=nullptr; }
int can(uint32_t c,When when,Choice* out,EventAt e) {
    int i=slot_of(c);
    if(!valid(i) || find(c)) return 0;
    Choice all[W_count];int n=0;
    auto b=bond(c);int jobs=trade_of(c);
    for(int j=0;j<W_count;++j) if(kWill[j].when&when) {
        Choice q;
        if(fits(q,j,i,when,e,-1,b,jobs)) all[n++]=q;
    }
    std::sort(all,all+n,[](const Choice& a,const Choice& b_){return a.weight>b_.weight;});
    int count[6]={},m=0;
    for(int j=0;j<n && m<16;++j) if(count[all[j].kind]++<7) out[m++]=all[j];
    return m;
}
Choice choose(uint32_t c,When when,EventAt e) {
    Choice a[16];int n=can(c,when,a,e);
    float sum=0;
    for(int j=0;j<n;++j) sum+=a[j].weight;
    float draw=sum*share(c,uint32_t(now()*7)+e.deed);
    for(int j=0;j<n;++j) if((draw-=a[j].weight)<=0) return a[j];
    return {};
}
void options(uint32_t c,When when,char* out,size_t room,EventAt e) {
    Choice a[16];int n=can(c,when,a,e);
    size_t used=0;*out=0;
    for(int j=0;j<n;++j) {
        char to[48];label(a[j],to,sizeof to);
        if(used+std::strlen(a[j].name)+std::strlen(to)+3>room) break;
        used+=size_t(std::snprintf(out+used,room-used,"%s%s%s%s",used?";":"",a[j].name,*to?"=":"",to));
    }
}
bool begin(uint32_t c,const char* name,const char* to,By by,When when,EventAt e,int place) {
    int i=slot_of(c),id=number(name);
    if(id<0 || !valid(i) || find(c)) return false;
    Choice q;
    if(!fits(q,id,i,when,e,place,bond(c),trade_of(c))) return false;
    if(to && *to) {
        char expected[48];label(q,expected,sizeof expected);
        if(std::strcmp(expected,to)) return false;
    }
    if(when==Own)for(auto& r:runs) if(r.c!=kNobody && r.s.when==Own)return false;
    for(auto& r:runs) if(r.c==kNobody) {
        r=Run();
        r.id=id;r.pick=q;r.i=i;r.c=c;r.e=e;
        if(when==Event)r.focus=e.deed?kDeedAt|int(e.deed&0xffffff):mark|int(&r-runs);
        if(when==Town && q.other!=kNobody)r.focus=kSlotAt|slot_of(q.other);
        r.s.name=q.name;r.s.end=Going;r.s.when=when;r.s.by=by;
        r.s.together=when==Talk;
        r.s.personal=quarrel(id) || fond_choice(id);
        r.herX=g.now.x;r.herZ=g.now.z;
        if(quarrel(id)) {r.cause=rebuke.how;r.herX=rebuke.x;r.herZ=rebuke.z;clear_reply();}
        r.quiet=when==Own && silent && !kWill[id].yes.n;
        auto& p=body(i).now;
        r.x=p.x;r.z=p.z;r.last=now();
        recent[cursor++%256]={c,id,now(),p.x,p.z,when};
        wake_will(i);
        return true;
    }
    return false;
}

namespace {
const Line declined={L"Never mind, then.",L"\uadf8\ub7fc \ub2e4\uc74c\uc5d0\uc694."};
const Line behind={L"I can't keep up!",L"\ub108\ubb34 \ube68\ub77c\uc694!"};
const Line blocked={L"Sorry, I can't get through.",L"\ubbf8\uc548\ud574\uc694. \uae38\uc774 \ub9c9\ud614\ub124\uc694."};
Span path(const Run& r) {return r.failed?kWill[r.id].otherwise:kWill[r.id].steps;}
const Line* pick(Span a,uint32_t c) {return a.n?&kLine[a.first+dice(c,uint32_t(now()))%a.n]:nullptr;}
void speak(Run& r,const Line* a) {
    if(!a || r.quiet) return;
    r.heard=false;r.said=a;r.until=now()+2.8;
}
void remember(uint32_t c,int item) {
    auto& v=gifts();
    if(item==I_umbrella || item==I_coat) {v.loan=item;v.lender=c;}
    if(item<I_note && item!=I_umbrella && item!=I_coat) return;
    if(v.count==32) {std::memmove(v.entries,v.entries+1,31*sizeof(Given));--v.count;}
    v.entries[v.count++]={c,uint32_t(item),g.now.minute};
}
void mark_done(Run& r) {
    auto& m=kWill[r.id].marks;
    if(r.s.when!=Town && (r.s.when!=Event || r.e.hers || r.id==W_see_to_her)) {
        minds::Talk t{};
        t.trust=m.trust;t.liking=m.liking;t.debt=m.debt;t.respect=m.respect;t.fear=m.fear;
        t.feel[Joy]=uint8_t(m.mood);
        talked(r.c,g.now.minute,t);
    } else if(m.mood) ease_need(r.c,g.now.minute,Fun,m.mood,Company,m.mood);
    auto& p=body(r.i).now;
    if(m.deed) {
        uint32_t to=r.s.when==Town?r.pick.other:r.s.when==Event?r.e.subject:kNobody;
        deed({as_who(r.c),to!=kNobody?as_who(to):r.s.when==Town || r.s.when==Event?kNobody:kLara,m.deed,p.x,p.z,g.now.minute,0});
    }
    if(r.id==W_picture_together && give_ && give_({r.c,"photograph",0,0,-1}))remember(r.c,I_photograph);
    if(r.id==W_cover_him && r.e.subject<g.n) cover(r.e.subject);
    if(r.id==W_ring_for_help && focus::town().now.ring) focus::town().now.ring(r.e.deed);
}
void finish(Run& r,End end) {
    if(end==Done) mark_done(r);
    if(end==Walked && r.s.when==Talk) {
        minds::Talk t{};t.liking=-2;t.kind=Ignored;talked(r.c,g.now.minute,t);
    }
    r.s.end=end;r.s.waiting=r.s.away=r.s.together=false;
    last[finished++%32]={r.c,r.s};
    wake_will(r.i);
    if(r.guest!=kNobody) wake_will(slot_of(r.guest));
    r.c=r.guest=kNobody;
}
int dest(const Run& r,int kind) {
    switch(kind) {
    case T_her:return kLaraAt;
    case T_it:return r.e.deed?kDeedAt|int(r.e.deed&0xffffff):mark|int(&r-runs);
    case T_away:return kBackAt;
    case T_none:return r.focus;
    case T_him:case T_friend:case T_passer:case T_family:case T_constable:case T_doctor:case T_crowd:case T_busker:{
        int j=slot_of(r.pick.other);
        return available(j) && body(j).id==r.pick.other?kSlotAt|j:-1;
    }
    default:return r.pick.place>=0?kPlaceAt|r.pick.place:-1;
    }
}
Move walk(int at,float reach,float pace=0) {
    Move m={ActWalk,0,LookAhead,at,.28f,0};
    m.up=true;m.reach=reach;m.pace=pace;m.haste=pace>1.8f;
    return m;
}
void fail(Run& r,End why) {
    r.failed=why;r.s.step=0;r.s.waiting=r.s.away=false;r.since=-1;
    r.said=nullptr;
    if(r.s.personal) {
        r.s.withdrawing=true;
        if(r.guest!=kNobody) {
            wake_will(slot_of(r.guest));
            r.guest=r.s.joined=kNobody;
        }
    }
}
bool guest_move(Run& r,int i,Move& m) {
    if(!valid(i) || child(i) || with_child(i) || !available(r.i) || body(r.i).id!=r.c) {finish(r,Interrupted);return false;}
    auto& p=body(r.i).now;
    float d=far(i,p.x,p.z);
    int at=kSlotAt|r.i;
    if(d>1.85f) {
        m=walk(at,1.45f);
        if(d>4) {m.at|=kOffAt;m.off=-1.5f;}
    } else {
        r.s.joined=r.guest;
        m={uint8_t(r.id==W_picture_together?ActPhoto:ActListen),0,LookAt,at,.4f,0};
    }
    return true;
}
bool close_enough(int i,float d) {
    auto& w=body(i);
    if(!standing || running || climbing || w.doing!=walkers::Stand || w.speed>.08f*M ||
       std::hypot(g.now.vx,g.now.vz)>.08f*M || d<.33f || d>.85f || std::fabs(w.now.y-g.now.y)>.24f*M)
        return false;
    float dx=(w.now.x-g.now.x)/(d*M), dz=(w.now.z-g.now.z)/(d*M);
    return dx*std::sin(g.now.yaw)+dz*std::cos(g.now.yaw)>.86f &&
           dx*std::sin(w.now.yaw)+dz*std::cos(w.now.yaw)<-.86f;
}
bool perform(Run& r,Move& m) {
    auto& w=body(r.i);
    auto& a=kWill[r.id];
    const double t=now();
    float d=gap(r.i);
    if(r.s.personal && !r.failed) {
        if(child(r.i) || with_child(r.i)) {finish(r,Interrupted);return false;}
        if(!r.s.leaving && !r.joinedWalk &&
           (d>3 || climbing || running || dist(g.now.x,g.now.z,r.herX,r.herZ)>.55f))
            fail(r,Walked);
    }
    for(int guard=0;guard<16;++guard) {
        Span seq=path(r);
        if(r.s.step>=seq.n) {
            if(r.failed && !seq.n && r.since<0) {
                r.since=t;
                m={ActShrug,0,LookLara,-1,1.2f,0};return true;
            }
            finish(r,r.failed?r.failed:Done);return false;
        }
        auto& s=kStep[seq.first+r.s.step];
        bool fresh=r.since<0;
        if(fresh) {
            r.lastX=w.now.x;r.lastZ=w.now.z;r.progress=r.since=t;
            r.wait=r.inside=-1;r.issue=0;
            r.askX=g.now.x;r.askZ=g.now.z;
        }
        float elapsed=float(t-r.since);
        if(fresh && !r.s.step && !r.failed && a.a.n) {
            bool says=false;
            for(int j=0;j<seq.n;++j) says|=kStep[seq.first+j].op==O_say;
            if(!says)speak(r,pick(a.a,r.c));
        }
        int at=dest(r,s.op==O_act || s.op==O_give?T_none:s.arg);
        r.s.target=at;
        if(at_slot(r.focus) && (!available(at_number(r.focus)) || body(at_number(r.focus)).id!=r.pick.other))
            r.focus=-1;
        m={ActStand,0,uint8_t(r.focus>=0?LookAt:r.s.when==Town?LookAhead:LookLara),r.focus,.3f,0};
        bool done=false,bad=false;
        if(!fresh && w.barred && !r.failed) bad=true;
        else switch(s.op) {
        case O_say:case O_say2:
            if(fresh) {
                auto line=pick(s.op==O_say?a.a:a.b,r.c);
                if(r.failed && !r.s.personal)line=r.failed==Barred?&blocked:&declined;
                speak(r,line);
                if(!r.failed && r.id==W_in_her_face)fight::does(r.c,"in_face");
                if(!r.failed && r.id==W_back_off)fight::does(r.c,"hands_up");
            }
            m.act=w.doing==walkers::Sit?ActSitTalk:quarrel(r.id) && !r.failed?
                (r.id==W_back_off?ActTalkNervous:ActTalkAngry):ActTalk;
            done=elapsed>=(r.quiet?.2f:1.9f);
            break;
        case O_face:
            if(at<0) bad=true;
            else {r.focus=at;m.look=LookAt;m.at=at;done=elapsed>=.5f;}
            break;
        case O_act:
            if(fresh && r.id==W_blush && (!fight::fond(r.c,1) || !fight::does(r.c,"bashful"))) {bad=true;break;}
            m.act=uint8_t(s.arg);
            if(r.s.joined!=kNobody && slot_of(r.s.joined)>=0) {m.look=LookAt;m.at=kSlotAt|slot_of(r.s.joined);}
            done=elapsed>=s.n;
            if(done && s.arg==ActPhoto && r.id==W_take_her_picture && give_ && give_({r.c,"photograph",0,0,-1})) remember(r.c,I_photograph);
            if(done && r.id==W_bet_she_cant && s.arg==ActListen && !facts.stunt) {fail(r,Refused);continue;}
            break;
        case O_leave:
            r.s.leaving=true;
            if(child(r.i) || with_child(r.i)) {done=true;break;}
            m=walk(kBackAt,.6f);m.seconds=2;
            done=!fresh && (w.arrived || elapsed>=2);
            break;
        case O_ask:
            r.s.waiting=true;
            m.act=w.doing==walkers::Sit?ActSitTalk:ActListen;
            if(r.reply<0 || elapsed>s.n) {fail(r,Refused);continue;}
            done=r.reply>0 || (!r.s.personal && d<2.4f && dist(g.now.x,g.now.z,r.askX,r.askZ)>1.25f);
            if(done) {r.s.waiting=false;r.reply=0;}
            break;
        case O_call:
            if(at<0 || child(at_number(at))) {bad=true;break;}
            if(fresh) {
                if(find(r.pick.other) || !valid(at_number(at)) || with_child(at_number(at))) {bad=true;break;}
                r.guest=r.pick.other;wake_will(at_number(at));
            }
            m.at=at;m.look=LookAt;m.act=elapsed<1?ActWave:ActWait;
            if(r.s.joined!=kNobody) {
                if(r.wait<0) r.wait=t;
                done=t-r.wait>1.5;
            }
            bad=elapsed>24;
            break;
        case O_tell:
            if(at<0) {bad=true;break;}
            m.act=ActTalk;m.look=LookAt;m.at=at;
            if(fresh && r.e.deed) pass_word(r.e.deed,r.pick.other,r.c,0,0);
            done=elapsed>2;
            break;
        case O_with:
            if(at<0) {bad=true;break;}
            m.at=at;m.look=LookAt;m.act=ActHearRelaxed;
            if(far(at_number(at),w.now.x,w.now.z)>2.2f) {
                if(child(r.i)) {bad=true;break;}
                m=walk(at,1.3f);
            }
            done=elapsed>s.n;
            break;
        case O_shove:case O_slap:case O_fight:case O_hug:case O_cheek:{
            const bool angry=hands(r.id);
            if(r.issue>0) {done=t>=r.issue;break;}
            if(elapsed>5 || !on_pavement(w.now.x,w.now.z,g.now.x,g.now.z)) {bad=true;break;}
            if(d>.8f) {
                m=walk(kLaraAt,angry?.72f:.59f,1.15f);
                m.into=true;m.seconds=.1f;
                break;
            }
            m.seconds=.1f;
            if(!close_enough(r.i,d))break; // he turns to her. She need never turn.
            if(!angry && !fight::fond(r.c,r.id-W_blush+1)) {bad=true;break;}
            if(hands_on) {
                // From here on his hands are the street fight's: contact, her answer, the friends.
                if(!hands_on(r.c,s.op==O_shove?0:s.op==O_slap?1:s.op==O_fight?2:s.op==O_hug?5:6)) {bad=true;break;}
                r.issue=t;
                break;
            }
            const char* clip=s.op==O_shove?"shove":s.op==O_slap?"slap":s.op==O_fight?"guard":
                s.op==O_hug?"embrace":"cheek";
            if(!fight::does(r.c,clip)) {bad=true;break;}
            // Finish the provocation that led to this. It was her words,
            // never a fabricated ShovedHim or HitHim, that started it.
            if(angry)fight::provoke(r.c,r.cause,.15f);
            r.issue=t+(s.op==O_hug?2.2:s.op==O_cheek?1.6:1.);
            break;
        }
        case O_arm:case O_hand:{
            float speed=std::hypot(g.now.vx,g.now.vz)/M;
            if(d>=3 || running || climbing || speed>2.6f) {
                if(r.joinedWalk && d<3)done=true;
                else {fail(r,Walked);continue;}
                break;
            }
            int side=mark|8|int(&r-runs);
            float x,z;
            if(!point(side,x,z) || !on_pavement(w.now.x,w.now.z,x,z)) {bad=true;break;}
            float left=far(r.i,x,z);
            if(!r.joinedWalk && elapsed>6) {bad=true;break;}
            if(left<.38f && d<1.05f && hands_on) {
                if(!hands_on(r.c,s.op==O_arm?3:4)) {bad=true;break;}
                r.joinedWalk=true;done=true;
                break;
            }
            if(left<.38f && d<1.05f) {
                const char* clip=s.op==O_arm?"arm_in_arm":"hand_in_hand";
                const char* playing=nullptr;
                // One pass at a time. A looping pose would survive a separation.
                if(!r.joinedWalk || (t>=r.issue && fight::clip_time(r.c,&playing)<0)) {
                    if(!fight::fond(r.c,r.id-W_blush+1) || !fight::does(r.c,clip,(std::max)(.6f,speed/1.4f))) {
                        bad=true;break;
                    }
                    r.issue=t+.5;
                    r.joinedWalk=true;
                }
            }
            if(left>.14f || speed>.1f) {
                m=walk(side,.13f,clamp(speed+(left>.38f?.8f:0.f),.5f,2.6f));
                m.into=true;
            } else {m.look=LookAt;m.at=mark|64|int(&r-runs);}
            m.seconds=.1f;
            break;
        }
        case O_pay:case O_give:{
            const bool flower=s.op==O_give && s.arg==I_flower; // BRAWL
            if(d>(flower?.94f:1.12f)) {
                if(d>4 || elapsed>8 || child(r.i)) {bad=true;break;}
                m=walk(kLaraAt,flower?.86f:.98f);r.issue=0;break;
            }
            m.act=s.op==O_pay?ActPay:ActHandOver;m.look=LookLara;
            if(!r.issue && flower && ((r.id==W_give_a_flower && !fight::fond(r.c,2)) ||
               !(hands_on?hands_on(r.c,7):fight::does(r.c,"flower")))) {
                bad=true;break;
            }
            if(!r.issue && !flower && s.op==O_give && hands_on) hands_on(r.c,8);   // she takes it out of his hand
            if(!r.issue) r.issue=t+.8;
            if(t>=r.issue && !r.handed) {
                Effect effect={r.c,s.op==O_pay?"money":items[s.arg],a.marks.heal,s.op==O_pay?int(s.n):0,r.pick.place};
                if(!give_ || !give_(effect)) {bad=true;break;}
                if(s.op==O_give) remember(r.c,s.arg);
                r.handed=true;
            }
            done=t>=r.issue+.75;
            break;
        }
        case O_beside:{
            float speed=std::hypot(g.now.vx,g.now.vz)/M;
            if(speed>2.8f || d>4.8f || r.wait>=0) {
                if(r.wait<0) {r.wait=t;speak(r,&behind);}
                if(t-r.wait>2) {finish(r,Walked);return false;}
                m.act=ActWinded;break;
            }
            r.s.together=true;
            if(dist(w.now.x,w.now.z,r.lastX,r.lastZ)>.45f){
                r.progress=t;r.lastX=w.now.x;r.lastZ=w.now.z;
            }
            if(t-r.progress>=24) {done=true;break;}
            if(speed>.2f || d>1.4f) m=walk(mark|8|int(&r-runs),.45f,clamp(speed+.25f,1.f,2.25f));
            done=elapsed>=s.n;
            break;
        }
        default:{
            bool in=s.op==O_in, away=s.arg==T_away, back=s.op==O_back;
            if(back) at=mark|16|int(&r-runs);
            if(at<0) {bad=true;break;}
            if(r.id==W_fetch_tea || r.id==W_fetch_ice || r.id==W_flower_for_her || r.id==W_turn_back_again)
                r.s.away=s.arg!=T_her || d>2.3f;
            if(s.arg==T_her && (r.s.away || r.s.when!=Talk) && dist(g.now.x,g.now.z,r.x,r.z)>(r.s.when==Talk?6.f:16.f)) {
                if(r.wait<0) r.wait=t;
                m.act=ActLookRound;
                if(t-r.wait>=2) {finish(r,Walked);return false;}
                break;
            }
            if(s.op==O_lead && s.arg!=T_it) {
                r.s.together=true;
                if(d>5) {
                    if(r.wait<0) r.wait=t;
                    m.act=ActWait;m.look=LookLara;r.progress=t;
                    if(t-r.wait>25) {fail(r,Walked);continue;}
                    break;
                }
                r.wait=-1;
            }
            if(in && w.hid) {
                if(r.inside<0) r.inside=t;
                m.act=kActInside;m.at=at;m.up=true;
                done=t-r.inside>=s.n;break;
            }
            float x=r.x,z=r.z;
            if(!away && !where_is(at,x,z)) {bad=true;break;}
            // A child can approach a spot on this pavement, never follow a
            // moving adult. The goal cannot move again between decisions.
            if(child(r.i) && (at_slot(at) || at==kLaraAt)) {
                if(fresh){r.fixedX=x;r.fixedZ=z;}
                if(dist(x,z,r.fixedX,r.fixedZ)>1.2f || dist(x,z,r.x,r.z)>3.6f){bad=true;break;}
                at=mark|32|int(&r-runs);
                x=r.fixedX;z=r.fixedZ;
            }
            float left=far(r.i,x,z);
            float reach=s.op==O_near?s.n:back?.8f:at_place(at)?1.65f:1.12f;
            if(child(r.i) && (s.arg==T_her && dist(g.now.x,g.now.z,r.askX,r.askZ)>1.8f ||
                dist(x,z,r.x,r.z)>7 || !on_pavement(w.now.x,w.now.z,x,z) || (s.arg==T_her && d>5))) {bad=true;break;}
            if(s.op==O_sit && w.doing==walkers::Sit && w.place==at_number(at)) {done=true;break;}
            if(!in && s.op!=O_sit && (away?(!fresh && w.arrived) || left>=5:left<=reach+.08f)) {
                r.focus=away?-1:at;done=true;
                if(s.arg==T_her) r.s.away=false;
                break;
            }
            if(dist(r.lastX,r.lastZ,w.now.x,w.now.z)>.45f) {
                r.lastX=w.now.x;r.lastZ=w.now.z;r.progress=t;
            }
            if(t-r.progress>12 || elapsed>160) {bad=true;break;}
            float pace=s.op==O_run?3.25f:s.op==O_lead?clamp(std::hypot(g.now.vx,g.now.vz)/M+.2f,1.05f,2.2f):0;
            m=walk(at,reach,pace);
            if(in) m.act=kActInside;
            if(s.op==O_sit) m.as=ActSit;
            if(away) {m.at=kOffAt|(r.e.deed?kDeedAt|int(r.e.deed&0xffffff):kLaraAt);m.off=6;}
            else if(!child(r.i) && !at_place(at) && left>4) {m.at|=kOffAt;m.off=-3.5f;}
            break;
        }
        }
        if(bad) {
            if(r.failed) {finish(r,r.failed);return false;}
            fail(r,Barred);continue;
        }
        if(!done) return true;
        ++r.s.step;r.since=-1;
    }
    finish(r,Barred);return false;
}
}
bool point(int at,float& x,float& z) {
    if((at&7)>=6) return false;
    auto& r=runs[at&7];
    if(r.c==kNobody) return false;
    if(at&64) {
        const auto& w=body(r.i);
        x=w.now.x+M*std::sin(g.now.yaw);
        z=w.now.z+M*std::cos(g.now.yaw);
    }
    else if(at&32) {x=r.fixedX;z=r.fixedZ;}
    else if(at&16) {x=r.x;z=r.z;}
    else if(at&8) {
        float side=(r.c&1?1.f:-1.f)*M;
        float speed=std::hypot(g.now.vx,g.now.vz);
        float dx=speed>40?g.now.vx/speed:std::sin(g.now.yaw), dz=speed>40?g.now.vz/speed:std::cos(g.now.yaw);
        bool pair=stroll(r.id);
        if(pair)side=-(r.id==W_take_her_arm?.54f:.65f)*M; // BRAWL
        float ahead=pair?(std::min)(speed*.25f,.48f*M):M*.45f;
        x=g.now.x+dz*side+dx*ahead;z=g.now.z-dx*side+dz*ahead;
        int land=g.world.net->lies(x,z);
        if(land<0 || (land&24)) {x=g.now.x-dz*side;z=g.now.z+dx*side;}
    } else {x=r.e.x;z=r.e.z;}
    return true;
}
void stop(uint32_t c,End why) {if(auto r=find(c)) finish(*r,why);}
bool move(uint32_t c,Move& out) {
    Run* r=find(c);
    if(!r) return false;
    if(r->c!=c) return guest_move(*r,slot_of(c),out);
    if(!valid(r->i) || body(r->i).id!=c) {finish(*r,Interrupted);return false;}
    r->last=now();
    return perform(*r,out);
}
State state(uint32_t c) {
    if(auto r=find(c)) return r->s;
    for(unsigned j=0;j<32 && j<finished;++j) {
        auto& v=last[(finished-1-j)%32];if(v.c==c) return v.s;
    }
    return {};
}
void did(uint32_t c,char* out,size_t room) {
    if(!room)return;
    auto s=state(c);
    const char* const names[]={"","going","done","refused","barred","walked","interrupted"};
    char name[48]{};
    if(s.joined!=kNobody) {
        Choice guest;
        guest.other=s.joined;
        label(guest,name,sizeof name);
    }
    std::snprintf(out,room,"%s%s%s%s%s",s.name,*s.name?" ":"",s.waiting?"waiting":names[s.end],
        s.joined==kNobody?"":*name?" joined by ":" joined",name);
    auto& v=gifts();
    for(unsigned j=v.count;j>0;--j) {
        auto& item=v.entries[j-1];
        if(item.citizen!=c || !item.item || item.item>=sizeof items/sizeof *items)continue;
        const auto n=std::strlen(out);
        if(room>n+20)std::snprintf(out+n,room-n,"%sgave %s",n?", ":"",items[item.item]);
        break;
    }
}
void answer(uint32_t c,bool yes) {
    if(auto r=find(c);r && r->c==c && r->s.waiting) {r->reply=yes?1:-1;wake_will(r->i);}
}
const wchar_t* row(uint32_t c,bool yes,bool ko) {
    if(auto r=find(c);r && r->s.waiting) {
        auto& a=kWill[r->id];auto p=pick(yes?a.yes:a.no,c);
        if(p) return ko?p->ko:p->en;
    }
    return L"";
}
const wchar_t* line(uint32_t c,bool ko) {
    if(auto r=find(c);r && r->c==c && r->said && now()<r->until) return ko?r->said->ko:r->said->en;
    return L"";
}
Gifts& gifts() {static Gifts v;return v;}
bool give_back(uint32_t c) {
    auto& v=gifts();
    if(v.lender!=c || !v.loan) return false;
    v.loan=0;v.lender=kNobody;
    minds::Talk t{};t.trust=2;t.debt=-4;t.kind=Returned;talked(c,g.now.minute,t);
    return true;
}
bool shelter() {
    if(gifts().loan) return true;
    for(auto& r:runs) if(r.c!=kNobody && r.id==W_hold_umbrella && available(r.i) && gap(r.i)<1.6f) return true;
    return false;
}
bool ice(uint32_t c) {
    auto r=find(c);return r && r->id==W_fetch_ice && r->issue>0;
}
bool caption(uint32_t& who,const wchar_t*& text,bool ko) {
    for(auto& r:runs) if(r.c!=kNobody && *r.comment && !r.heard && now()<r.until && gap(r.i)<12) {
        who=r.c;text=r.comment;r.heard=true;*r.comment=0;return true;
    }
    for(auto& r:runs) if(r.c!=kNobody && !r.heard && r.s.when!=Talk && now()<r.until && r.said && gap(r.i)<12) {
        who=r.c;text=ko?r.said->ko:r.said->en;r.heard=true;return true;
    }
    return false;
}
bool position(int place,float& x,float& z) {
    if(!g.on || place<0 || unsigned(place)>=g.world.net->places.n) return false;
    auto& p=g.world.net->places[place];x=p.x;z=p.z;return true;
}
namespace {
bool ready_for(const focus::Crowd& c,int i) {
    auto& a=c.m[i];auto& p=a.human;
    if(c.down && a.role==focus::Helper) return false; // FEEL
    if(a.gone || !p.available || p.age<18 || p.id==g.now.with || !valid(p.slot) ||
       c.phase>=focus::Disperse || c.tended || c.is("child_alone") || i==c.lead ||
       a.role==focus::Passer || a.role==focus::Fleer || a.role==focus::Frozen || a.role==focus::Subject ||
       a.role==focus::Shepherd || a.role==focus::Child || now()-focus::town().shot<6) return false;
    if(c.danger && !c.quiet && c.shots) return false;
    return p.trained || p.working || p.courage>=55 || a.role==focus::Helper || a.role==focus::Kin ||
        a.role==focus::Second || a.role==focus::Caller || a.role==focus::Owner || a.role==focus::Friend;
}
EventAt event_of(const focus::Crowd& c,int& size) {
    auto& a=c.event;
    EventAt e;
    e.x=a.p.x*M;e.z=a.p.z*M;e.down=c.down;e.hers=(a.facts&odd::Hers)!=0;
    e.subject=a.subject;e.owner=a.owner;e.deed=a.deed;
    Deed d{};
    if(a.deed && deed_of(a.deed,d)) {
        size=d.size?d.size:event_size(d.kind);e.group=group_of(d.kind);
        if(d.kind==Theft && d.who && d.who!=kNobody) e.subject=as_citizen(d.who);
    } else {
        size=a.glance?0:c.down?60:c.is("into_the_water") || c.is("crash")?40:20;
        e.group=c.down?4:c.is("into_the_water")?10:c.is("in_tears")?8:c.is("crash")?3:c.is("quarrel")?7:9;
    }
    return e;
}
}
bool role(uint32_t c) {
    auto r=find(c);
    if(!r || r->s.when!=Event)return false;
    int i;auto crowd=focus::town().member(c,i);
    return !crowd || (ready_for(*crowd,i) && crowd->event.deed==r->e.deed);
}
void events() {
    auto& stage=focus::town();
    if(g.now.armed || g.now.riding || now()-stage.shot<6) {incident.pending=false;return;}
    for(int k=0;k<focus::places;++k) {
        auto& c=stage.groups[k];auto& memo=dealt[k];
        if(!c.type || c.phase>=focus::Disperse || now()-c.began<1) continue;
        if(memo.number!=c.number) memo={c.number};
        int size=0;
        auto e=event_of(c,size);
        if(!memo.asked && size>=30 && now()-incident.since>=40 && !c.is("shot_fired")) {
            dialogue::Scene ask{};
            for(auto& a:ask.cast)a.citizen=kNobody;
            int rank[dialogue::kCast]={};
            for(int j=0;j<c.n;++j) if(ready_for(c,j)) {
                auto& a=c.m[j];auto& p=a.human;
                float d=gap(p.slot);
                if(d>25)continue;
                int score=100+p.courage+60*p.trained+90*(a.role==focus::Helper || a.role==focus::Kin)-int(d*2);
                int pos=0;while(pos<dialogue::kCast && rank[pos]>=score)++pos;
                if(pos==dialogue::kCast)continue;
                dialogue::Actor actor{};
                actor.citizen=p.id;actor.metres=d;
                std::snprintf(actor.role,sizeof actor.role,"%s",focus::name(a.role));
                e.role=a.role;
                options(p.id,Event,actor.can,sizeof actor.can,e);
                if(!*actor.can)continue;
                for(int h=dialogue::kCast-1;h>pos;--h){ask.cast[h]=ask.cast[h-1];rank[h]=rank[h-1];}
                ask.cast[pos]=actor;rank[pos]=score;
            }
            if(rank[0]) {
                ask.magic=dialogue::kMagic;ask.serial=++serial;ask.minute=uint32_t(g.now.minute);
                Search search{0,T_view,-1};
                ask.place=uint32_t(around(slot_of(ask.cast[0].citizen),40,matches,&search));
                std::snprintf(ask.tags,sizeof ask.tags,"%s%s%s%s",c.event.key,e.hers?" hers":"",e.down?" down":"",g.now.rain>.2f?" rain":"");
                std::wmemcpy(ask.event,c.type->en,(std::min)(size_t(159),std::wcslen(c.type->en)));
                incident={ask,now(),c.number,e,true};memo.asked=true;
            }
        }
        for(int j=0;j<c.n;++j) {
            auto& a=c.m[j];uint32_t id=a.human.id;
            if(memo.tried&(1u<<j) || !ready_for(c,j) || now()-c.began<1+1.85*share(id,c.number))continue;
            memo.tried|=1u<<j;
            if(memo.acted&(1u<<j))continue;
            e.role=a.role;
            auto q=choose(id,Event,e);
            if(q.name && begin(id,q.name,"",Weights,Event,e))memo.acted|=1u<<j;
        }
    }
}
bool scene(dialogue::Scene& out) {
    if(!incident.pending || now()-incident.since>12 || g.now.armed || now()-focus::town().shot<6)return false;
    out=incident.ask;return true;
}
void answered(const dialogue::Answered& reply) {
    dialogue::Scene ask;
    if(!scene(ask) || reply.serial!=ask.serial || reply.magic!=dialogue::kMagic || reply.state!=dialogue::Whole)return;
    incident.pending=false;
    for(auto& d:reply.cast) {
        if(d.citizen==kNobody || !*d.will.name || find(d.citizen))continue;
        bool invited=false;
        for(auto& a:ask.cast)if(a.citizen==d.citizen)invited=true;
        int j;auto c=focus::town().member(d.citizen,j);
        if(!invited || !c || c->number!=incident.group || !ready_for(*c,j))continue;
        auto& memo=dealt[c-focus::town().groups];
        if(memo.acted&(1u<<j))continue;
        auto e=incident.e;e.role=c->m[j].role;
        if(begin(d.citizen,d.will.name,d.will.to,Model,Event,e)) {
            memo.acted|=1u<<j;
            if(auto r=find(d.citizen);r && *d.line) {
                std::wmemcpy(r->comment,d.line,95);r->quiet=true;r->until=now()+3;
            }
        }
    }
}
void reset() {
    clear_reply();posture(true,false,false);
    nextOwn=nextStreet=stuntUntil=lostUntil=sampleAt=0;track=ownCount=streetIndex=0;silent=false;
    incident=Incident();for(auto& m:dealt)m={};
    for(auto& r:runs) r=Run();
    for(auto& v:recent) v={kNobody,0,0,0,0,Talk};
    cursor=0;finished=0;facts={};
}
// The same crowd is very often still in view half a second later. Try only
// a few new faces, in rotation. The pause starts when somebody actually acts.
bool direct(const int* slots,int n,bool may_approach) {
    if(!n || g.now.armed || g.now.riding || g.now.room>=0)return false;
    int town=0;bool own=false;
    for(auto& r:runs) if(r.c!=kNobody) {
        if(r.s.when==Own)own=true;
        if(r.s.when==Town && gap(r.i)<30)++town;
    }
    if(!nextOwn)nextOwn=now()+120+60*share(body(slots[0]).id,17);
    bool due=may_approach && !own && now()>=nextOwn && std::hypot(g.now.vx,g.now.vz)<2.5f*M;
    int want=n>=13?3:n>=6?2:1;
    if((!due && town>=want) || now()<nextStreet)return own;
    nextStreet=now()+.45;
    for(int k=0;k<(std::min)(4,n);++k) {
        int i=slots[(streetIndex++)%unsigned(n)];
        if(!valid(i) || gap(i)>27)continue;
        uint32_t c=body(i).id;
        if(find(c))continue;
        if(due && gap(i)<8) {
            silent=ownCount%2==1;
            Choice a[16];int count=can(c,Own,a);
            float best=0;const char* name=nullptr;
            for(int j=0;j<count;++j) {
                int id=number(a[j].name);
                if(silent && kWill[id].yes.n)continue;
                float score=a[j].weight*share(c,uint32_t(now())+id);
                if(score>best){best=score;name=a[j].name;}
            }
            if(name && begin(c,name,"",Director,Own)) {
                ++ownCount;nextOwn=now()+120+60*share(c,ownCount);return true;
            }
        }
        if(town<want) {
            auto q=choose(c,Town);
            if(q.name && begin(c,q.name,"",Director,Town))++town;
        }
    }
    return own;
}
void step() {
    if(now()>=sampleAt && !g.now.riding) {
        sampleAt=now()+2;
        auto& p=tracks[track%12];
        if(track>=12 && dist(p.x,p.z,g.now.x,g.now.z)<3) {
            float away=0;
            for(auto& q:tracks)away=(std::max)(away,dist(p.x,p.z,q.x,q.z));
            if(away>8)lostUntil=now()+10;
        }
        p={g.now.x,g.now.z};++track;
    }
    auto& v=gifts();
    double lent=g.now.minute;
    if(v.loan) for(unsigned j=v.count;j>0;--j) {
        const auto& item=v.entries[j-1];
        if(item.citizen==v.lender && item.item==v.loan) {lent=item.minute;break;}
    }
    if(v.loan && ((!facts.wet && g.now.rain<.1f) || g.now.minute-lent>720)) {
        minds::Talk t{};t.liking=-2;talked(v.lender,g.now.minute,t);
        v.lender=kNobody;v.loan=0;
    }
    for(auto& r:runs) if(r.c!=kNobody) {
        int j=r.guest==kNobody?-1:slot_of(r.guest);
        if(r.joinedWalk && (running || climbing || std::hypot(g.now.vx,g.now.vz)>2.6f*M) &&
           valid(r.i) && body(r.i).id==r.c && !r.failed) {finish(r,Done);continue;}
        if(!valid(r.i) || body(r.i).id!=r.c || now()-r.last>28 || now()<r.last ||
           (r.guest!=kNobody && (!valid(j) || body(j).id!=r.guest || child(j))))finish(r,Interrupted);
    }
}
} }
