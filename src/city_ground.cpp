#include "city_ground.h"
#include "city_world.h"
#include "city_particles.h"
#include <algorithm>
#include <cwchar>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <cmath>

namespace trmod { namespace ground {
namespace {
bool eq(const char* a,const char* b){return !std::strcmp(a,b);}
template<size_t N> void put(wchar_t (&s)[N],const wchar_t* p){
    size_t i=0;
    for(;i+1<N && p[i];++i)s[i]=p[i];
    s[i]=0;
}
uint32_t hash(const wchar_t* p){
    uint32_t x=2166136261u;
    while(*p)x=(x^uint32_t(*p++))*16777619u;
    return x;
}
bool used(const Talk& t,const wchar_t* p){
    const auto h=hash(p);
    return std::find(t.used,t.used+t.usedN,h)!=t.used+t.usedN;
}
const char* seat(Seat k){
    static const char* keys[]={"street","at_stop","at_bench","in_queue","at_counter","in_pub","shelter","lift","train"};
    return keys[k];
}
bool recent(const Talk& t,const wchar_t* line){
    return used(t,line) || std::find(t.avoid,t.avoid+t.avoidN,hash(line))!=t.avoid+t.avoidN;
}
struct Pair {const wchar_t *en,*kr;};
const wchar_t* voice(const Talk& t,std::initializer_list<Pair> lines){
    for(unsigned i=0;i<lines.size();++i){
        const auto& v=lines.begin()[(t.here.seed+t.turns+i)%lines.size()];
        if(!recent(t,v.en) && !recent(t,v.kr))return t.here.ko?v.kr:v.en;
    }
    return t.here.ko?lines.begin()->kr:lines.begin()->en;
}
bool test(const Talk& t,const char* c){
    const auto& h=t.here;
    if(eq(c,"faded"))return t.here.shared.kind==Place && h.seed%4==0;
    if(eq(c,"again"))return t.repeat>1;
    if(eq(c,"to_child") || eq(c,"child"))return h.age<13;
    if(eq(c,"woman"))return h.woman;
    if(eq(c,"man"))return !h.woman;
    if(eq(c,"adult") || eq(c,"grown"))return h.age>=18;
    if(eq(c,"lonely"))return h.lonely;
    if(eq(c,"drunk"))return h.drunk;
    if(eq(c,"friday"))return h.friday;
    if(eq(c,"holiday"))return h.holiday;
    if(eq(c,"night"))return int(h.minute)%1440>=1200 || int(h.minute)%1440<360;
    if(eq(c,"busy"))return h.hurry || h.working;
    if(eq(c,"work"))return h.working;
    if(eq(c,"cross"))return h.cross;
    if(eq(c,"half_knows"))return h.halfKnown;
    if(eq(c,"blunt"))return h.courtesy<45;
    if(eq(c,"war+"))return h.war>=60;
    if(eq(c,"tal+"))return h.tal>=60;
    if(eq(c,"tal-"))return h.tal<=40;
    if(eq(c,"pat-"))return h.pat<=40;
    if(eq(c,"now_work"))return h.working;
    if(eq(c,"car_here"))return h.onCar;
    if(eq(c,"visitor"))return h.visiting;
    if(eq(c,"local"))return !h.visiting;
    if(eq(c,"knows_her"))return h.known;
    if(eq(c,"first"))return !t.turns;
    if(eq(c,"wet"))return h.wet;
    if(eq(c,"rain"))return h.rain;
    if(eq(c,"low") || eq(c,"sad") || eq(c,"bad_news"))return h.sad;
    if(eq(c,"hurry"))return h.hurry;
    if(eq(c,"saw") || eq(c,"told")){
        if(t.line.claim<0)return t.facts.tag && t.facts.tag(t.facts.user,c);
        return t.claims[t.line.claim].source==(eq(c,"saw")?Saw:Told);
    }
    if(c[0] && (c[1]=='<' || c[1]=='>') && (c[0]=='h'||c[0]=='a')){
        int n=c[0]=='a'?h.age:int(h.minute)%1440/60;
        return c[1]=='<'?n<std::atoi(c+2):n>std::atoi(c+2);
    }
    return eq(c,seat(h.seat)) || (t.facts.tag && t.facts.tag(t.facts.user,c));
}
bool fits(const Talk& t,const char* p){
    while(*p){
        bool ok=false;
        const bool neg=*p=='!';
        if(neg)++p;
        for(;;){
            char tag[48]; int i=0;
            while(*p && *p!=' ' && *p!='/'){if(i>=47)return false;tag[i++]=*p++;}
            tag[i]=0;
            ok|=test(t,tag);
            if(*p!='/')break;
            ++p;
        }
        if(neg==ok)return false;
        while(*p==' ')++p;
    }
    return true;
}
void keep(Talk& t,Move m,Topic topic,Aspect a,bool her){
    if(t.moves==6){for(int i=0;i<5;++i)t.recent[i]=t.recent[i+1];--t.moves;}
    t.recent[t.moves++]={m,topic,a,her};
}
void push(Talk& t,Topic q){
    if(q.kind==None)return;
    int i=0;
    while(i<3 && !(t.hand[i]==q))++i;
    while(i){t.hand[i]=t.hand[i-1];--i;}
    t.hand[0]=q;
}
int times(const Talk& t,Topic q,Aspect a){
    for(int i=0;i<t.count;++i)if(t.asked[i].topic==q && t.asked[i].aspect==a)return t.asked[i].times;
    return 0;
}
bool question(Move m){return m==Ask || m==Follow || m==Doubt || m==Remark;}
Style style(const Here& h){
    if(h.age<13)return Child;
    if(h.age>=18 && h.admiration>=75)return Adores;
    if(h.hurry)return Busy;
    if(h.age>74 && h.odd)return Forgetful;
    if(h.suspicious)return Suspicious;
    if(h.pri>75)return Proud;
    if(h.foreign || (h.war>70 && h.pat>50))return Helps;
    return h.pat>70 || h.liking>40?Patient:Plain;
}
const wchar_t* words(bool ko,Value v){
    switch(v){
    case Fine:return ko?L"\uad1c\ucc2e\uc544\uc694.":L"I'm fine.";
    case Hot:return ko?L"\ub354\uc6cc\uc11c\uc694.":L"I was hot.";
    case Slipped:return ko?L"\ubbf8\ub044\ub7ec\uc84c\uc5b4\uc694.":L"I slipped.";
    case Looking:return ko?L"\ub204\uad74 \uc880 \ucc3e\ub290\ub77c\uace0\uc694.":L"I was looking for someone.";
    case Sorry:return ko?L"\uc8c4\uc1a1\ud574\uc694.":L"Sorry.";
    case Signed:return ko?L"\uc5ec\uae30\uc694.":L"There you are.";
    case No:return ko?L"\uc9c0\uae08\uc740 \uc880 \uc5b4\ub824\uc6cc\uc694.":L"Sorry, I can't.";
    case Confirm:return ko?L"\ub124, \ub9de\uc544\uc694.":L"I am.";
    case Help:return ko?L"\ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?":L"Can I give you a hand?";
    default:return L"";
    }
}
}
const char* name(Kind k){
    static const char* keys[]={"event","matter","person","place","relation","plan","thing","exploit","her_claim","weather","setting","small","none"};
    return keys[k];
}
const char* name(Aspect a){return a<NoAspect?world::kAspects[a].name:"none";}
const char* name(Style s){return world::kStyles[s].name;}
const char* name(Move m){
    static const char* keys[]={"attention","greet","ask","tell","guess","react","follow","doubt","remark","praise","offer","request","order","warn","complain","apologise","thank","encourage","remind","notice_repeat","close","yes","hurry","nod","does_not_know","refuse","accept","decline","forgive","wave_off","pause","leave","insist","grant","explain","aside","ask_back","slip","send_on"};
    return keys[m];
}
const char* name(Source s){
    static const char* keys[]={"saw","heard","told","Lara","guesses","knows","self","paper","broadcast"};return keys[s];
}
const char* name(Value v){
    static const char* keys[]={"left","fine","hot","slipped","looking","sorry","signed","refused","yes","help"};return keys[v];
}
bool answers(Move before,Move after){
    const auto* m=world::find(world::kMoves,name(before));
    return m && world::has(m->replies,name(after));
}
namespace {
bool fill(const wchar_t* text,std::initializer_list<Slot> slots,wchar_t (&s)[256]){
    size_t n=0;
    for(auto p=text;*p;){
        if(*p==L'{'){
            char key[24]{};int k=0;++p;
            while(*p && *p!=L'}' && k<23)key[k++]=char(*p++);
            if(*p++!=L'}')return false;
            const wchar_t* value=nullptr;
            for(auto v:slots)if(eq(key,v.key))value=v.value;
            if(!value || !*value)return false;
            auto len=std::wcslen(value);
            while(len && std::wcschr(L".!? ",value[len-1]))--len;
            if(!len || n+len>=256)return false;
            const bool start=!n || (n>=2 && std::wcschr(L".!?",s[n-2]));
            std::copy_n(value,len,s+n);
            if(start && s[n]>=L'a' && s[n]<=L'z')s[n]-=32;
            else if(!start && eq(key,"short") && s[n]>=L'A' && s[n]<=L'Z' && s[n]!=L'I')s[n]+=32;
            n+=len;
        }else if(*p==L'['){
            wchar_t w[32]{};int k=0;++p;
            while(*p && *p!=L']' && k<31)w[k++]=*p++;
            if(*p++!=L']')return false;
            small::particle(s,n,w);
            const auto len=std::wcslen(w);
            if(n+len>=256)return false;
            std::copy_n(w,len,s+n);n+=len;
        }else if(n<255)s[n++]=*p++;
        else return false;
    }
    s[n]=0;
    return n>0;
}
const wchar_t* choose(const Talk& t,const char* key,const char** tone,wchar_t* out,size_t capacity,std::initializer_list<Slot> slots){
    int n=0,rank=-1;
    const auto* p=world::lines(key,n);
    const wchar_t* best=nullptr;
    for(int i=0;i<n;++i){
        const auto& l=p[(t.here.seed+uint32_t(t.turns)*17+i)%n];
        const auto* text=t.here.ko?l.ko:l.en;
        const bool binds=std::wcschr(text,L'{')!=nullptr;
        if(binds!=bool(slots.size()) || !fits(t,l.cond))continue;
        if((t.here.sad || t.here.age<13 || (t.here.tal<50 && std::strncmp(key,"again ",6))) && (eq(l.tone,"amused") || eq(l.tone,"dry")))continue;
        int score=0;
        if(*l.cond){
            score=3;
            for(auto word=l.cond;*word;++word)if(*word==' ')score+=3;
        }
        if(t.here.age<13 && (std::strstr(l.cond,"a<") || std::strstr(l.cond,"child")))score+=2;
        if(std::strstr(l.cond,"nurse") || std::strstr(l.cond,"doctor") || std::strstr(l.cond,"constable"))++score;
        if(eq(key,"row passes_time remark")){
            if(t.here.seat==Stop && (!std::strstr(l.cond,"at_stop") || std::wcsstr(l.en,L"the nine") || std::wcsstr(l.en,L"Running late")))continue;
            if(t.here.seat==Stop && std::strchr(l.cond,' '))++score;
            if(std::strstr(l.cond,seat(t.here.seat)))score+=2;
        }
        if(std::wcsstr(l.en,L"love") && !(t.here.woman && t.here.age>40) && !(t.here.shopkeeper && t.here.age>50))continue;
        if(eq(key,"say greet.again person") && (eq(l.cond,"faded")!=test(t,"faded") || eq(l.cond,"work")))continue;
        if(t.here.seat==Bench && std::wcsstr(l.en,L"stop here"))continue;
        if(eq(key,"say tell.where place") && t.here.age>=13 && std::wcsstr(l.en,L"Are you lost"))continue;
        if(eq(key,"say wave_off place") && std::wcsstr(l.en,L"point you right"))continue;
        if(eq(key,"say tell.where place") && (std::wcsstr(l.en,L"always been") || std::wcsstr(l.en,L"Know where I mean")))continue;
        if(eq(key,"say tell.when place") && (std::wcsstr(l.en,L"About ") || std::wcsstr(l.en,L"just gone")))continue;
        if(eq(key,"say send_on.where place") && eq(l.cond,"visitor"))continue;
        if(eq(key,"row passes_time remark") && t.here.seat==Pub && std::wcsstr(l.en,L"Your local"))continue;
        if(eq(key,"say remark setting") && t.here.seat==Pub && !std::wcsstr(l.en,L"complain"))continue;
        if(eq(key,"say ask.what_next none") && (eq(l.cond,"at_bench") || (!t.here.working && eq(l.cond,"at_counter"))))continue;
        if(eq(key,"say send_on.where place") && !*l.cond && !t.here.visiting && !binds)continue;
        if(eq(key,"row asks_him_ok ask.how_is") && std::wcsstr(l.en,L"pale"))continue;
        if(score<=rank)continue;
        wchar_t result[256];
        if(binds){
            if(!out || !fill(text,slots,result) || std::wcslen(result)>=capacity)continue;
            if(!std::strncmp(key,"row ",4) && std::wcslen(result)>(t.here.ko?24u:46u))continue;
            text=result;
        }
        if(used(t,text))continue;
        const bool templateLine=binds && std::strncmp(key,"row ",4);
        const auto form=templateLine?hash(l.en):0;
        if(form && (std::find(t.avoid,t.avoid+t.avoidN,form)!=t.avoid+t.avoidN ||
            std::find(t.phrasing,t.phrasing+(std::min)(7,t.turns),form)!=t.phrasing+(std::min)(7,t.turns)))continue;
        if(std::strncmp(key,"row ",4) && std::find(t.avoid,t.avoid+t.avoidN,hash(text))!=t.avoid+t.avoidN)continue;
        if(form && t.turns<7)t.phrasing[t.turns]=form;
        rank=score;
        if(binds){std::copy_n(text,std::wcslen(text)+1,out);best=out;}
        else best=text;
        if(tone)*tone=l.tone;
    }
    return best;
}
}
bool wording(const Talk& t,const char* key,wchar_t* out,size_t capacity,std::initializer_list<Slot> slots){
    return slots.size() && choose(t,key,nullptr,out,capacity,slots);
}
const wchar_t* pick(const Talk& t,const char* key,const char** tone){
    return choose(t,key,tone,nullptr,0,{});
}
Decision weigh(const Want& h,const char* purpose){
    Decision d;
    const auto* p=world::find(world::kPurposes,purpose);
    if(!p || !eq(p->to,"her"))return d;
    const bool admirer=eq(purpose,"autograph") || eq(purpose,"photograph");
    const int shy=(std::max)(0,65-h.courage);
    int extra=std::atoi(p->cost);
    if(!std::strncmp(p->cost,"shy",3))extra=shy+(p->cost[3]=='+'?std::atoi(p->cost+4):0);
    if(eq(p->cost,"25-tal/4"))extra=25-h.talk/4;
    if(!std::strncmp(p->cost,"courtesy/",9))extra=h.courtesy/(std::max)(1,std::atoi(p->cost+9));
    d.cost=32+(!h.met?16:0)+h.fame*3+(h.busy?40:0)+(h.armed?100:0)+(h.runs?60:0)+
        (h.hurry?25:0)+(h.rain?12:0)+h.courtesy/4-h.courage/3-h.talk/5+
        (h.company?-6:9)-(h.nudged && h.company?26:0)+extra;
    if(admirer){
        if(!h.fan || h.age<13 || !h.recognises || h.unsafe)return d;
        d.drive=h.admiration*h.exposure/100;
    }else d.drive=h.urgency+(std::max)(0,h.liking)/5;
    if(h.armed || h.runs || h.busy || h.unsafe)return d;
    d.dare=d.drive>0 && d.drive>d.cost && (!admirer || h.courage>=55 || (h.nudged && h.company));
    d.hesitate=admirer && !d.dare && d.drive>=35;
    return d;
}
bool Measure::permits(double sec,bool ordinary_)const{
    return sec-times[next]>=900 && sec-times[(next+3)%4]>=120 && (!ordinary_ || sec-ordinary>=600);
}
void Measure::spoken(double sec,bool ordinary_){
    times[next]=sec;next=(next+1)%4;
    if(ordinary_)ordinary=sec;
}
Archive& memory(){static Archive a;return a;}
Invitation& waiting(){static Invitation a;return a;}
bool invite(uint32_t c,const char* event,const char* purpose,uint32_t number,Settled callback){
    const auto* p=world::find(world::kPurposes,purpose);
    if(c==~0u || waiting().citizen!=~0u || !p || !eq(p->to,"her"))return false;
    waiting()={c,event,purpose,number,callback};
    return true;
}
// Traffic groups include neighbouring shop fronts and stretches of track.
// Require a service name as well as a matching traffic group.
bool suitable(Need need,const char* bareName){
    if(need!=Station && need!=Tea && need!=PostOffice && need!=Chemist && need!=Doctor && need!=Dry)return true;
    char s[128]={};
    for(int i=0;i<127 && bareName[i];++i){
        const char c=bareName[i];
        s[i]=c>='A' && c<='Z'?char(c+32):c;
    }
    auto has=[&](const char* word){return std::strstr(s,word)!=nullptr;};
    if(need==Station)return !std::strcmp(s,"the station") || has("railway station") || has("underground station");
    if(need==Doctor)return has("infirmary") || has("hospital") || has("surgery");
    if(need==Chemist)return has("chemist") || has("pharmacy");
    if(need==PostOffice)return has("post office");
    return has("hotel") || (has("cafe") && !has("table")) || has("caf\xc3\xa9") || has("tea room") || has("tearoom") || has("coffee house") || has("coffee shop");
}
void time_words(wchar_t (&s)[32],bool ko,int minutes){
    const int rounded=(minutes+2)/5*5, m=rounded%60;
    const int h=(rounded/60+11)%12;
    const wchar_t* hours[]={L"one",L"two",L"three",L"four",L"five",L"six",L"seven",L"eight",L"nine",L"ten",L"eleven",L"twelve"};
    const wchar_t* korean[]={L"\ud55c",L"\ub450",L"\uc138",L"\ub124",L"\ub2e4\uc12f",L"\uc5ec\uc12f",L"\uc77c\uacf1",L"\uc5ec\ub35f",L"\uc544\ud649",L"\uc5f4",L"\uc5f4\ud55c",L"\uc5f4\ub450"};
    const wchar_t* parts[]={L"",L"five",L"ten",L"quarter",L"twenty",L"twenty-five",L"half"};
    if(ko){
        const wchar_t* mins[]={L"",L" \uc624 \ubd84",L" \uc2ed \ubd84",L" \uc2ed\uc624 \ubd84",L" \uc774\uc2ed \ubd84",L" \uc774\uc2ed\uc624 \ubd84",L" \ubc18",L" \uc0bc\uc2ed\uc624 \ubd84",L" \uc0ac\uc2ed \ubd84",L" \uc0ac\uc2ed\uc624 \ubd84",L" \uc624\uc2ed \ubd84",L" \uc624\uc2ed\uc624 \ubd84"};
        std::swprintf(s,32,L"%ls \uc2dc%ls%ls",korean[h],mins[m/5],minutes<rounded?L" \ub2e4 \ub3fc \uac00\uc694.":minutes>rounded?L" \uc870\uae08 \ub118\uc5c8\uc5b4\uc694.":m?L"\uc774\uc694.":L"\uc608\uc694.");
    }else{
        const auto* lead=minutes<rounded?L"Nearly ":minutes>rounded?L"Just gone ":L"";
        if(minutes>rounded && (m==25 || m==35))std::swprintf(s,32,L"About twenty-five %ls %ls.",m>30?L"to":L"past",hours[(h+(m>30))%12]);
        else if(!m)std::swprintf(s,32,L"%ls%ls o'clock.",lead,hours[h]);
        else std::swprintf(s,32,L"%ls%ls%ls%ls.",lead,parts[(m>30?60-m:m)/5],m>30?L" to ":m==30?L" ":L" past ",hours[(h+(m>30))%12]);
        if(*s>=L'a' && *s<=L'z')*s-=32;
    }
}
// A plan is a time in the future. "Just gone" would mean it has passed.
void due_at(wchar_t (&s)[192],bool ko,int minute,bool until){
    wchar_t time[32];time_words(time,ko,(minute+2)/5*5);
    if(ko){
        if(auto* suf=std::wcsstr(time,L"\uc774\uc694."))*suf=0;
        if(auto* suf=std::wcsstr(time,L"\uc608\uc694."))*suf=0;
        std::swprintf(s,192,until?L"%ls\uae4c\uc9c0\uc694.":L"%ls\ucbe4\uc5d0\uc694.",time);
    }else{
        time[0]+=32;
        std::swprintf(s,192,until?L"Till %ls":L"About %ls",time);
    }
}
bool direction(const Here& h,Topic q,Aspect a,float dx,float dz,const wchar_t* at,Claim& c){
    const bool ko=h.ko;
    const int metres=int(std::hypot(dx,dz)/434.f);
    c.topic=q;c.aspect=a;c.source=Knows;c.metres=metres;
    const unsigned v=(h.seed/7)%4;
    const wchar_t* way=std::fabs(dx)>std::fabs(dz)?(dx>0?(ko?L"\ub3d9\ucabd":L"east"):(ko?L"\uc11c\ucabd":L"west")):
        (dz>0?(ko?L"\ubd81\ucabd":L"north"):(ko?L"\ub0a8\ucabd":L"south"));
    if(a==Where && metres<8){put(c.words,ko?L"\ubc14\ub85c \uc5ec\uae30\uc694.":L"Just here.");return true;}
    if(a==Where && at && *at && std::wcslen(at)<72){
        if(q.id==Telephone || q.id==PostBox){
            if(!ko){
                if(const auto* on=std::wcsstr(at,L" on "))put(c.detail,on+1);
            }else{
                put(c.detail,at);
                if(auto* last=std::wcsrchr(c.detail,L' '))*last=0;
                else c.detail[0]=0;
            }
        }
        const wchar_t* en[]={L"%ls.",L"Over there, %ls.",L"%ls. That way.",L"Try %ls."};
        const wchar_t* kr[]={L"%ls \ucabd\uc774\uc694.",L"\uc800\uae30 %ls \ucabd\uc774\uc694.",L"%ls \ucabd\uc73c\ub85c \uac00\uc138\uc694.",L"%ls \ucabd\uc73c\ub85c \uac00 \ubcf4\uc138\uc694."};
        std::swprintf(c.words,192,(ko?kr:en)[v],at);
        if(q.id==PostOffice){
            std::swprintf(c.words,192,ko?L"%ls\uc73c\ub85c \ucb49 \uac00\uc138\uc694.":L"Head %ls from here.",way);
        }else if(q.id==Station){
            const wchar_t* road=std::wcsstr(at,L" on ");
            if(!ko && road)std::swprintf(c.words,192,L"Head %ls towards %ls.",way,road+4);
            else if(ko)std::swprintf(c.words,192,L"%ls\uc73c\ub85c \uac00\uc2dc\uba74 %ls\uc774 \ub098\uc640\uc694.",way,at);
        }
        if(q.id==Tea && !std::wcsstr(at,ko?L"\ub85c\ub4dc":L" on ") && metres>80)
            std::swprintf(c.words,192,ko?L"%ls\uc73c\ub85c \uac00\uc2dc\uba74 %ls \ucabd\uc774\uc5d0\uc694.":L"%ls. Head %ls.",ko?way:at,ko?at:way);
        if(c.words[0]>=L'a' && c.words[0]<=L'z')c.words[0]-=32;
        c.next=What;
        const wchar_t* ask[]={L"Is it far?",L"How far is that?",L"Can I walk it?",L"Much of a walk?"};
        const wchar_t* askKo[]={L"\uba40\uc5b4\uc694?",L"\uc5bc\ub9c8\ub098 \uac00\uc57c \ub3fc\uc694?",L"\uac78\uc5b4\uac08 \ub9cc\ud574\uc694?",L"\ud55c\ucc38 \uac78\ub824\uc694?"};
        put(c.ask,(ko?askKo:ask)[v]);return true;
    }
    if(a!=Where && a!=What)return false;
    const int round=metres<50?5:metres<200?10:50;
    int m=(metres+round/2)/round*round;
    if(a==What){
        if(m<25)put(c.words,ko?L"\ubc14\ub85c \uc800\uae30\uc608\uc694.":L"Only a few steps.");
        else if(m<100){
            const wchar_t* en[]={L"Only a minute away.",L"About a minute on foot.",L"Yes, a minute at most.",L"No, barely a minute."};
            const wchar_t* kr[]={L"\ud55c 1\ubd84\uc774\uba74 \ub3fc\uc694.",L"\uac78\uc5b4\uc11c 1\ubd84\ucbe4\uc694.",L"\ub124, 1\ubd84\uc774\uba74 \uac00\uc694.",L"\uc544\ub1e8, 1\ubd84\ub3c4 \uc548 \uac78\ub824\uc694."};
            put(c.words,(ko?kr:en)[v]);
        }
        else{
            const int minutes=(std::max)(2,(m+45)/80);
            const wchar_t* en[]={L"About %d minutes on foot.",L"Give it %d minutes.",L"Yes. About %d minutes, I'd say.",L"Call it %d minutes."};
            const wchar_t* kr[]={L"\uac78\uc5b4\uc11c \ud55c %d\ubd84\uc774\uc694.",L"%d\ubd84\ucbe4 \uc7a1\uc73c\uc138\uc694.",L"\ub124, \ud55c %d\ubd84 \uac78\ub9b4 \uac70\uc608\uc694.",L"%d\ubd84 \uc815\ub3c4\uc694."};
            const wchar_t* number[]={L"",L"one",L"two",L"three",L"four",L"five",L"six",L"seven",L"eight",L"nine",L"ten",L"eleven",L"twelve"};
            if(!ko && minutes<=12){
                const wchar_t* spoken[]={L"About %ls minutes on foot.",L"Give it %ls minutes.",L"Yes. About %ls minutes.",L"Call it %ls minutes."};
                std::swprintf(c.words,192,spoken[v],number[minutes]);
            }else std::swprintf(c.words,192,(ko?kr:en)[v],minutes);
        }
        c.sure=70;return true;
    }
    std::swprintf(c.words,192,ko?L"%ls\uc73c\ub85c \ud55c %d\ubbf8\ud130\ucbe4 \uac00\uc138\uc694.":L"Head %ls. About %d metres.",way,m);
    return true;
}
bool passing(const Here& h,bool moving,bool again,bool priority){
    return moving && !again && !priority && !h.looks && !h.working && h.seat==Street && !*h.purpose &&
        h.shared.kind==None && h.visible.kind==None && !h.sad && !h.wronged && !h.hurt && !h.wet && h.marked.kind==None;
}
void open(Talk& t,const Here& h,Facts facts,const Archive& a){
    t.~Talk(); new(&t) Talk();
    for(const auto& speaker:a.previous)
        for(int i=0;i<speaker.count;++i)t.avoid[t.avoidN++]=speaker.lines[i];
    t.here=h;t.facts=facts;t.style=style(h);
    t.patience=std::clamp(35+h.pat/2+h.liking/4-(h.hurry?30:0),10,100);
    t.interest=std::clamp(20+h.tal/2+h.liking/3+h.admiration/3,5,100);
    t.ease=h.liking>40 && h.met?3:h.met?1:0;
    bool prior=false;
    for(int i=a.n-1;i>=0;--i){
        const auto& d=a.kept[i];
        double age=h.minute-d.minute;
        if(age<0 || age>7*1440)continue;
        if(d.citizen==h.citizen){
            t.ease=(std::max)(t.ease,int(d.ease));
            if(age<10){
                for(int j=0;j<d.n;++j){
                    const auto& r=d.asked[j];
                    if(age+r.ago<10)t.asked[t.count++]={{Kind(r.kind),r.id},Aspect(r.aspect),r.times,d.minute-r.ago};
                }
                if(d.ended==Patience && t.style!=Adores)t.ended=Patience;
            }
            if((d.flags&1) && h.shared.kind==None)t.here.shared={Kind(d.kind),d.topic};
        }
        if(!prior && (d.claim==Hot || d.claim==Slipped) &&
           (!h.shared.id || h.shared.kind!=Event || d.about==h.shared.id) && (d.citizen==h.citizen || (age>60 && facts.related && facts.related(facts.user,d.citizen)))){
            t.prior=Value(d.claim);t.priorTopic={Kind(d.subject),d.about};t.toldBy=d.citizen;prior=true;
        }
    }
    const bool ko=h.ko;
    auto initial=[&](Move m,const wchar_t* en,const wchar_t* kr,const char* why){
        t.line.move=m;t.line.because=why;put(t.line.words,ko?kr:en);
    };
    auto start=[&](Move m,const char* why,std::initializer_list<Pair> lines){
        auto text=voice(t,lines);initial(m,text,text,why);
    };
    if(t.ended==Patience)initial(Leave,L"I really must go.",L"\uc800 \uc815\ub9d0 \uac00 \ubd10\uc57c \ud574\uc694.","already ended, ten minutes");
    else if(*h.purpose){
        if(eq(h.purpose,"ask_her_help"))push(t,{Matter,h.citizen});
        else if(h.shared.kind!=None)push(t,h.shared);
        else push(t,{Event,h.shared.id});
        if(eq(h.purpose,"you_said") && (t.prior==Hot || t.prior==Slipped)){
            push(t,t.priorTopic);t.here.event="into_the_water";t.open=Why;
            initial(Ask,L"Hang on. Why did you go in, then?",L"\uc7a0\uae50\ub9cc\uc694. \uadf8\ub798\uc11c \uc65c \ubb3c\uc5d0 \ub4e4\uc5b4\uac00\uc2e0 \uac70\uc608\uc694?",h.purpose);
        }else if(eq(h.purpose,"autograph")){initial(Attention,L"Excuse me. Are you Lara Croft?",L"\uc800\uae30, \ud639\uc2dc \ub77c\ub77c \ud06c\ub85c\ud504\ud2b8 \uc528\uc608\uc694?",h.purpose);t.open=Who;}
        else if(eq(h.purpose,"are_you_ok")){initial(Ask,L"Are you all right?",L"\uad1c\ucc2e\uc73c\uc138\uc694?",h.purpose);t.open=HowIs;}
        else if(eq(h.purpose,"that_is_mine") || eq(h.purpose,"take_it_up"))initial(Complain,h.onCar?L"Oi! That's my car!":L"Mind what you're doing!",h.onCar?L"\uc800\uae30\uc694! \uadf8\uac70 \uc81c \ucc28\uc608\uc694!":L"\uc880 \uc870\uc2ec\ud574 \uc8fc\uc138\uc694!",h.purpose);
        else if(eq(h.purpose,"thank"))initial(Thank,L"I wanted to say thanks.",L"\uc778\uc0ac\ub4dc\ub9ac\ub824\uace0\uc694. \uace0\ub9c8\uc6cc\uc694.",h.purpose);
        else if(eq(h.purpose,"ask_her_help")){initial(Request,L"Could you give me a hand?",L"\uc800 \uc880 \ub3c4\uc640\uc8fc\uc2e4\ub798\uc694?",h.purpose);t.open=Next;}
        else if(eq(h.purpose,"say_hello"))initial(Greet,L"Hello again.",L"\ub610 \ubd59\ub124\uc694.",h.purpose);
        else if(eq(h.purpose,"tell_her")){
            Claim c;c.topic=t.hand[0];
            if(facts.get && facts.get(facts.user,c.topic,What,c)){
                initial(Tell,c.words,c.words,name(c.source));t.claims[0]=c;t.line.claim=0;t.n=1;
                if(const auto* lead=pick(t,"come tell_her greet");lead && std::wcslen(lead)+std::wcslen(c.words)<254)
                    std::swprintf(t.line.words,256,L"%ls %ls",lead,c.words);
            }else{initial(Close,L"Oh, never mind.",L"\uc544, \uc544\ub2c8\uc5d0\uc694.","news lost");end(t,NothingOpen);}
        }
        else if(eq(h.purpose,"scold") || eq(h.purpose,"stop_that"))
            initial(Complain,L"Could you stop that, please?",L"\uc880 \uadf8\ub9cc\ud574 \uc8fc\uc2e4\ub798\uc694?",h.purpose);
        else if(eq(h.purpose,"give_room") || eq(h.purpose,"calm_down"))
            initial(Warn,L"Stand back, please.",L"\uc880 \ubb3c\ub7ec\uc11c \uc8fc\uc138\uc694.",h.purpose);
        else if(eq(h.purpose,"sit_down") || eq(h.purpose,"offer_dry") || eq(h.purpose,"can_i_help")){
            initial(Offer,L"Can I help?",L"\ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?",h.purpose);t.open=HowIs;
        }
        else if(eq(h.purpose,"come_down"))initial(Warn,L"Down you come, please.",L"\uc880 \ub0b4\ub824\uc624\uc138\uc694.",h.purpose);
        else {initial(Ask,L"What happened?",L"\uc5b4\ub5bb\uac8c \ub41c \uac70\uc608\uc694?",h.purpose);t.open=Why;}
        char key[96];std::snprintf(key,sizeof key,"come %s %s",h.purpose,name(t.line.move));
        if(!eq(h.purpose,"autograph") && !eq(h.purpose,"that_is_mine") && !eq(h.purpose,"tell_her") && !eq(h.purpose,"you_said"))
            if(const auto* s=pick(t,key))put(t.line.words,s);
        if(eq(h.purpose,"ask_her_help") || eq(h.purpose,"take_it_up")){
            Claim c;c.topic=t.hand[0];
            if(facts.get && facts.get(facts.user,c.topic,What,c)){
                t.claims[0]=c;t.line.claim=0;t.n=1;
                wchar_t opening[256];put(opening,t.line.words);
                if(std::wcslen(opening)+std::wcslen(c.words)<254)
                    std::swprintf(t.line.words,256,L"%ls %ls",opening,c.words);
                else put(t.line.words,c.words);
            }else if(eq(h.purpose,"ask_her_help")){
                initial(Close,L"Sorry. Never mind.",L"\uc544, \uc544\ub2c8\uc5d0\uc694. \uc8c4\uc1a1\ud574\uc694.","matter closed");end(t,NothingOpen);
            }
        }
    }else if(h.hurry && !h.working){
        t.ended=Bus;
        start(Hurry,"late for next stop",{{L"Sorry, I've got to run.",L"\uc8c4\uc1a1\ud574\uc694, \uae09\ud574\uc11c\uc694."},{L"Not now. Sorry!",L"\uc9c0\uae08\uc740 \uc548 \ub3fc\uc694, \uc8c4\uc1a1\ud574\uc694!"},{L"Can't stop!",L"\ubc14\ube60\uc11c\uc694!"},{L"Sorry, I'm due somewhere.",L"\uc8c4\uc1a1\ud574\uc694, \uc57d\uc18d\uc774 \uc788\uc5b4\uc11c\uc694."}});
    }else if(h.age<13)initial(Yes,L"Yeah?",L"\uc751?","excuse me");
    else if(t.here.shared.kind==Place){
        auto old=t.here.shared;
        const bool faded=test(t,"faded");
        auto hello=pick(t,"say greet.again person");
        if(faded){
            t.here.shared={};t.stage=19;
            initial(Yes,L"Sorry, have we met?",L"\uc800\ud76c \uc804\uc5d0 \ub9cc\ub09c \uc801 \uc788\ub098\uc694?","memory faded");
        }else{
            push(t,old);t.open=True;t.stage=16;
            switch(old.id){
            case Tea:initial(Greet,L"Hello! Did you get your tea?",L"\ub610 \ubd59\ub124\uc694! \uadf8\ub54c \ucc28\ub294 \ub4dc\uc168\uc5b4\uc694?","earlier tea");break;
            case Station:initial(Greet,L"Ah! Did you make your train?",L"\uc544, \uadf8\ub54c \uae30\ucc28\ub294 \ud0c0\uc168\uc5b4\uc694?","earlier station");break;
            case PostOffice:initial(Greet,L"Was the post office open in the end?",L"\uadf8\ub0a0 \uc6b0\uccb4\uad6d\uc740 \ubb38 \uc5f4\uc5c8\uc5b4\uc694?","earlier post office");break;
            case PostBox:initial(Greet,L"Did you get that letter off?",L"\uadf8\ub54c \ud3b8\uc9c0\ub294 \ubd80\uce58\uc168\uc5b4\uc694?","earlier postbox");break;
            case Telephone:initial(Greet,L"Did you get through on that phone?",L"\uadf8\ub54c \uc804\ud654\ub294 \uc798 \ud558\uc168\uc5b4\uc694?","earlier telephone");break;
            default:initial(Greet,L"Hello. Did you find it all right?",L"\uc548\ub155\ud558\uc138\uc694. \uadf8\ub54c \uc798 \ucc3e\uc544\uac00\uc168\uc5b4\uc694?","earlier directions");break;
            }
            if(hello && h.seed%3==0 && std::wcschr(hello,L'?') && !std::wcsstr(hello,L"Lost") && !std::wcsstr(hello,L"\uc783"))put(t.line.words,hello);
        }
    }
    else if(h.sad)initial(Yes,L"Sorry. Yes?",L"\uc544, \ub124. \ub9d0\uc500\ud558\uc138\uc694.","distracted");
    else if(h.reading)initial(Yes,L"Sorry. Lost my place.",L"\uc7a0\uae50\ub9cc\uc694. \uc5b4\ub514\uae4c\uc9c0 \uc77d\uc5c8\ub354\ub77c.","reading");
    else if(h.withChild)initial(Yes,L"Stay by me, love. Yes?",L"\uc606\uc5d0 \uaf2d \ubd99\uc5b4 \uc788\uc5b4. \ub124, \ub9d0\uc500\ud558\uc138\uc694.","with a child");
    else if(h.carrying)initial(Yes,L"Mind the bag. Yes?",L"\uac00\ubc29 \uc870\uc2ec\ud558\uc138\uc694. \ub124?","bag in hand");
    else if(h.seat==Queue)initial(Yes,L"Back of the queue's that way.",L"\uc904\uc740 \uc800\ucabd\ubd80\ud130\uc608\uc694.","queue");
    else if(h.halfKnown)initial(Yes,L"Have we met somewhere?",L"\ud639\uc2dc \uc5b4\ub514\uc11c \ubd4c \uc801 \uc788\ub098\uc694?","half known");
    else if(h.seat==Bench && !h.working)start(Yes,"bench",{{L"There's room.",L"\uc5ec\uae30 \uc790\ub9ac \uc788\uc5b4\uc694."},{L"Want me to move up?",L"\uc880 \ube44\ucf1c \ub4dc\ub9b4\uae4c\uc694?"},{L"No one's sitting there.",L"\uac70\uae34 \ube48\uc790\ub9ac\uc608\uc694."}});
    else if(h.age>74 && h.odd)initial(Yes,L"Sorry, speak up a bit?",L"\ub124? \uc880 \ud06c\uac8c \ub9d0\uc500\ud574 \uc8fc\uc2dc\uaca0\uc5b4\uc694?","missed her words");
    else if(h.seat==Counter && h.working)start(Yes,"serving",{{L"Can I help you?",L"\ubb50 \ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?"},{L"Yes, what do you need?",L"\ub124, \ubb50 \ud544\uc694\ud558\uc138\uc694?"},{L"Yes, what are you after?",L"\ub124, \ubb50 \ucc3e\uc73c\uc138\uc694?"}});
    else if(h.working && h.seat==Street && (h.tal<38 || h.seed%3==0)){
        initial(Hurry,L"Sorry, I'm in the middle of something.",L"\uc8c4\uc1a1\ud574\uc694, \uc9c0\uae08 \uc77c\ud558\ub294 \uc911\uc774\ub77c\uc11c\uc694.","occupied");end(t,NothingOpen);
    }else if(h.working && ((h.woman && h.age>40) || (h.shopkeeper && h.age>50)))initial(Yes,L"Yes, love?",L"\ub124, \ub9d0\uc500\ud558\uc138\uc694.","at work");
    else if(h.working)start(Yes,"at work",{{L"Go on, then.",L"\ub124, \ub9d0\uc500\ud558\uc138\uc694."},{L"Yes? I've got a minute.",L"\ub124, \uc7a0\uae50\uc740 \uad1c\ucc2e\uc544\uc694."},{L"Sorry, did you want me?",L"\uc800 \ubd80\ub974\uc168\uc5b4\uc694?"},{L"One tick. Yes?",L"\uc7a0\uc2dc\ub9cc\uc694. \ub124?"}});
    else if(h.seat==Stop)start(Yes,"at the stop",{{L"Yes? Sorry, I was looking out for the bus.",L"\ub124? \uc8c4\uc1a1\ud574\uc694, \ubc84\uc2a4 \uc624\ub098 \ubcf4\ub290\ub77c."},{L"Sorry, were you talking to me?",L"\uc800\ud55c\ud14c \ud558\uc2e0 \ub9d0\uc500\uc774\uc138\uc694?"},{L"Yes? What is it?",L"\ub124? \ubb34\uc2a8 \uc77c\uc774\uc138\uc694?"}});
    else if(h.rain && h.seat==Counter && !h.working)initial(Yes,L"Awful out, isn't it?",L"\ubc16\uc5d0 \ube44 \uc624\uc8e0?","sheltering indoors");
    else if(h.rain && h.seat==Street && h.tal>47)initial(Yes,L"Bit wet to be standing about.",L"\ube44 \uc624\ub294\ub370 \ubb34\uc2a8 \uc77c\uc774\uc138\uc694?","rain");
    else if(h.tal<35)initial(Yes,L"Mm?",L"\uc608?","quiet");
    else if(h.war>66)initial(Yes,L"Can I help?",L"\ubb50 \ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?","warm");
    else if(h.pat<40)initial(Yes,L"What is it?",L"\ubb34\uc2a8 \uc77c\uc774\uc138\uc694?","short of patience");
    else initial(Yes,L"Yes?",L"\ub124?", "excuse me");
    if(t.line.move==Yes && recent(t,t.line.words)){
        start(Yes,t.line.because,{{L"Yes?",L"\ub124?"},{L"Me?",L"\uc800\uc694?"},{L"Sorry?",L"\uc608?"},{L"Mm?",L"\ub124?"},{L"Can I help?",L"\ub3c4\uc640\ub4dc\ub9b4\uae4c\uc694?"},{L"What's up?",L"\ubb34\uc2a8 \uc77c \uc788\uc5b4\uc694?"},{L"Hello.",L"\uc548\ub155\ud558\uc138\uc694."},{L"Yes, go on.",L"\ub124, \ub9d0\uc500\ud558\uc138\uc694."}});
    }
    keep(t,t.line.move,t.hand[0],t.open,false);
    t.used[t.usedN++]=hash(t.line.words);
}
int rows(const Talk& t,MoveOn out[4]){
    if(t.ended!=Going || !t.herTurn)return 0;
    const auto& h=t.here;
    const bool ko=h.ko,child=h.age<13;
    const Topic q=t.hand[0];
    int n=0;
    auto add=[&](Move m,Topic topic,Aspect a,const char* reason,const wchar_t* text,Value value=Unsaid){
        if(n>=4 || !text || !*text)return;
        if(question(m) && (topic.kind==Person || topic.kind==Relation) && !t.ease)return;
        for(int i=0;i<n;++i)if(!std::wcscmp(text,out[i].words) ||
            (question(m) && question(out[i].move) && out[i].topic==topic && out[i].aspect==a))return;
        out[n]={m,topic,a,value,reason,{}};
        put(out[n++].words,text);
    };
    auto answer=[&](Move m,Value v){
        auto text=words(ko,v);
        wchar_t row[80];
        if(m==Explain && !t.conflict && h.seed%3==2 && wording(t,"row explains tell.why",row,80,{{"why",text}}))text=row;
        add(m,q,t.open,"answers him",text,v);
    };
    if(t.stage==19 && !t.turns){
        add(Tell,q,What,"reminds him",ko?L"\uba70\uce60 \uc804\uc5d0 \uc81c\uac00 \uae38\uc744 \ubb3c\uc5b4\ubd24\uc5b4\uc694.":L"I asked you the way the other day.",Confirm);
        return n;
    }
    if(t.open!=NoAspect){
        if(t.open==Why && t.stage==17){
            add(Explain,q,Why,"he asks why",h.rain?(ko?L"\ube44 \uc624\ub294 \uac78 \ubcf4\ub2e4 \ubcf4\ub2c8 \ubb38\ub4dd\uc694.":L"Watching the rain, I suppose."):(ko?L"\uadf8\ub0e5 \ubb38\ub4dd \uad81\uae08\ud574\uc838\uc11c\uc694.":L"It just came to me."),Confirm);
            return n;
        }
        if(t.open==True && t.stage==18){
            add(Explain,q,True,"no quiz",ko?L"\uc544\ub1e8, \uadf8\ub0e5 \uad81\uae08\ud574\uc11c\uc694.":L"No. Just wondering.",Confirm);
            return n;
        }
        if(t.open==True && t.stage==16){
            const auto* line=ko?L"\ub124, \ub355\ubd84\uc5d0\uc694.":L"I did, thanks to you.";
            if(q.id==Tea)line=ko?L"\ub124, \ub450 \uc794\uc774\ub098\uc694.":L"Two cups, actually.";
            if(q.id==Station)line=ko?L"\ub124, \uac04\uc2e0\ud788\uc694.":L"Only just!";
            if(q.id==PostBox)line=ko?L"\ub124, \ubd80\ucce4\uc5b4\uc694.":L"Yes, it's on its way.";
            if(q.id==PostOffice)line=ko?L"\ub124, \uc5f4\ub824 \uc788\uc5c8\uc5b4\uc694.":L"Yes, it was.";
            add(Tell,q,True,"answers about last time",line,Confirm);
            answer(Refuse,No);return n;
        }
        if(t.open==True && t.stage>=11 && t.stage<=15){
            const wchar_t* en[]={L"Please. Lead on.",L"I'm all right, thanks.",L"Perhaps. I'm Lara.",L"A little under the weather.",L"Yes, I'll be fine."};
            const wchar_t* kr[]={L"\ub124, \ubd80\ud0c1\ub4dc\ub824\uc694.",L"\ub124, \uad1c\ucc2e\uc544\uc694.",L"\uae00\uc384\uc694. \uc804 \ub77c\ub77c\uc608\uc694.",L"\ubab8\uc774 \uc880 \uc548 \uc88b\uc544\uc11c\uc694.",L"\ub124, \uad1c\ucc2e\uc544\uc694."};
            add(Tell,q,True,"answers him",(ko?kr:en)[t.stage-11],Confirm);
            add(Refuse,q,True,"declines",ko?L"\ub410\uc5b4\uc694, \uace0\ub9d9\uc2b5\ub2c8\ub2e4.":L"No, thanks.",No);
            return n;
        }
        if(t.open==True && t.stage==10){
            add(Tell,q,True,"asked where from",ko?L"\uae38\uc744 \uc798 \ubab0\ub77c\uc11c\uc694.":L"I don't know this part of town.",Confirm);
            add(Refuse,q,True,"private",ko?L"\uadf8\ub0e5 \uae38\ub9cc \uc54c\ub824 \uc8fc\uc138\uc694.":L"Just the directions, please.",No);
            return n;
        }
        if(t.open==Why && t.style==Suspicious && !*h.event){
            add(Explain,q,Why,"asked why",ko?L"\ud655\uc778\ud558\uace0 \uc2f6\uc5b4\uc11c\uc694.":L"I just wanted to make sure.",Confirm);
        }
        else if(t.open==Who && eq(h.purpose,"autograph"))answer(Yes,Confirm);
        else if(t.open==Next && eq(h.purpose,"autograph"))answer(Grant,Signed);
        else if(t.open==Next && eq(h.event,"stands_on_it"))add(Accept,q,Next,"gets down",ko?L"\ub124, \ub0b4\ub824\uac08\uac8c\uc694.":L"All right, I'm coming down.");
        else if(t.open==Next)answer(Grant,Help);
        else if(t.open==HowIs)answer(Tell,Fine);
        else if(t.open==Why && eq(h.event,"into_the_water")){answer(Explain,Hot);answer(Explain,Slipped);}
        else if(t.open==Why && eq(h.event,"stands_on_it"))answer(Explain,Looking);
        else if(t.open==Why)add(Explain,q,Why,"asked why",ko?L"\uadf8\uac8c \uc880 \uad81\uae08\ud574\uc11c\uc694.":L"I was curious.",Confirm);
        else if(t.open==True && h.shared.kind==Place && h.shared.id==Telephone)
            add(Tell,q,True,"answers him",ko?L"\ub124, \ub355\ubd84\uc5d0\uc694.":L"Yes, thanks to you.",Confirm);
        else add(Tell,q,t.open,"answers him",ko?L"\ub124, \ub9de\uc544\uc694.":L"Yes, that's right.",Confirm);
        answer(Refuse,No);
        return n;
    }
    if(t.line.move==Complain || t.line.move==Warn || h.wronged)
        add(Apologise,q,Why,"she wronged him",words(ko,Sorry),Sorry);
    if(t.line.move==Thank)add(React,q,What,"he thanked her",ko?L"\uc544\ub2c8\uc5d0\uc694.":L"That's quite all right.");
    if(t.turns || t.line.claim>=0){
        if(t.line.claim>=0){
            const Claim& c=t.claims[t.line.claim];
            const Topic next=c.leads.kind!=None?c.leads:c.topic;
            if(c.next<NoAspect && !times(t,next,c.next)){
                const auto& a=world::kAspects[c.next];
                const auto* row=c.next==HowKnown && !*c.ask && c.source==Told?pick(t,"row any follow.how_known"):nullptr;
                wchar_t named[80];
                if(c.next==Who && next.kind==Relation && *c.detail &&
                    wording(t,"row any follow.who",named,80,{{"name",c.detail}}))row=named;
                add(Follow,next,c.next,"his last claim",row && c.next==Who?row:*c.ask?c.ask:row?row:ko?a.ko:a.en);
            }
            if(h.shared==c.topic && t.priorTopic.kind==Event && (t.prior==Hot || t.prior==Slipped)){
                add(React,c.topic,c.aspect,"old thread",ko?L"\uc544, \uadf8\ub798\uc694?":L"Oh, really?");
            }else if(c.topic.kind==Matter || h.sad){
                add(React,c.topic,c.aspect,"sympathy",ko?L"\uc18d\uc0c1\ud558\uc2dc\uaca0\uc5b4\uc694.":L"I'm sorry to hear that.");
                if(c.topic.kind==Matter && (c.aspect==Next || (c.aspect==HowIs && !h.sad && t.ease)))add(Offer,c.topic,Next,"need known",words(ko,Help),Help);
            }else if(c.source==Told || c.source==Guesses){
                add(Doubt,c.topic,True,"uncertain source",ko?L"\uc815\ub9d0\uc694?":L"Are you sure?");
            }else if(c.topic.kind==Place && c.aspect==Where && !child && t.repeat==1){
                auto thanks=pick(t,"row any thank");
                add(Thank,c.topic,c.aspect,"directions",thanks?thanks:ko?L"\uace0\ub9c8\uc6cc\uc694.":L"Thanks.");
            }else add(Thank,c.topic,c.aspect,"he answered",ko?child?L"\uace0\ub9c8\uc6cc.":L"\uace0\ub9c8\uc6cc\uc694.":L"Thanks.");
            if(t.ease && (c.topic.kind==Person || c.topic.kind==Relation) && !times(t,{Person,h.citizen},Who))
                add(Ask,{Person,h.citizen},Who,"introductions",ko?child?L"\uc774\ub984\uc774 \ubb50\uc57c?":L"\uc131\ud568\uc774 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?":L"What's your name?");
        }
        if(question(t.last.move) && t.line.move!=Refuse && t.line.move!=Unknown && t.line.move!=SendOn && t.line.move!=Complain){
            const auto& a=t.last;
            const wchar_t* once=ko?L"\uc8c4\uc1a1\ud55c\ub370 \ud55c \ubc88\ub9cc \ub354\uc694.":L"Sorry, once more?";
            const wchar_t* again=t.repeat>=3 && a.aspect==When?(ko?L"\uba87 \uc2dc\ub77c\uace0 \ud558\uc168\uc8e0?":L"What time was that?"):ko?L"\ub2e4\uc2dc \ub9d0\uc500\ud574 \uc8fc\uc2e4\ub798\uc694?":L"Could you say that again?";
            const bool way=a.aspect==Where;
            add(Ask,a.topic,a.aspect,"repeat last question",t.repeat==2?once:
                way?(ko?t.repeat==1?L"\uc5b4\ub514\ub77c\uace0\uc694?":L"\uc5b4\ub514\ub77c\uace0 \ud558\uc168\uc8e0?":t.repeat==1?L"Where did you say?":L"Where was it again?"):again);
        }
    }
    if(h.shared.kind!=None && !times(t,h.shared,What) && !(t.line.claim>=0 && t.claims[t.line.claim].topic==h.shared)){
        if(h.shared.kind==Place)
            add(Ask,h.shared,What,"earlier directions",ko?L"\uc800 \uae30\uc5b5\ud558\uc138\uc694?":L"Do you remember me?");
        else if(h.shared.kind==Matter || h.shared.kind==Relation)
            add(Ask,h.shared,What,"earlier talk",ko?L"\uadf8\ub54c \uadf8 \uc77c\uc740 \uc5b4\ub5bb\uac8c \ub410\uc5b4\uc694?":L"How did you get on?");
        else add(Ask,h.shared,What,"between us",ko?L"\uc6b0\ub9ac \uc804\uc5d0 \ub9cc\ub0ac\uc8e0?":L"Have we met before?");
    }
    if(h.sad && !times(t,{Matter,h.citizen},HowIs)){
        const auto* care=pick(t,"row asks_him_ok ask.how_is");
        add(Ask,{Matter,h.citizen},HowIs,"visible distress",care && !child?care:ko?child?L"\uad1c\ucc2e\uc544?":L"\uad1c\ucc2e\uc73c\uc138\uc694?":L"Are you all right?");
    }
    if(h.visible.kind!=None && !times(t,h.visible,What) && !(h.shared==h.visible))
        add(Ask,h.visible,What,"in view",ko?L"\ubb34\uc2a8 \uc77c\uc774\uc5d0\uc694?":L"What's happened?");
    if(h.marked.kind!=None && !times(t,h.marked,Where))
        add(Ask,h.marked,Where,"her destination",ko?L"\uc5ec\uae30\ub85c \uc5b4\ub5bb\uac8c \uac00\uc694?":L"Which way to here?");
    auto way=[&](Need k,const wchar_t* en,const wchar_t* kr){
        if(times(t,{Place,k},Where))return;
        wchar_t row[80];
        const wchar_t* text=ko?kr:en;
        if(k==Telephone || k==Doctor || k==Chemist){
            const wchar_t* place=k==Doctor?(ko?L"\ubcd1\uc6d0":L"the nearest doctor"):k==Chemist?(ko?L"\uc57d\uad6d":L"the chemist's"):
                (ko?L"\uacf5\uc911\uc804\ud654":L"the nearest phone box");
            if(wording(t,"row asks_way ask.where",row,80,{{"place",place}}))text=row;
        }
        add(Ask,{Place,k},Where,"her need",text);
    };
    if(h.hurt)way(Doctor,L"Where's the nearest doctor?",L"\uadfc\ucc98\uc5d0 \ubcd1\uc6d0\uc774 \uc5b4\ub514\uc608\uc694?");
    if(h.hurt && h.seat==Counter)way(Chemist,L"Where is the chemist?",L"\uc57d\uad6d\uc774 \uc5b4\ub514\uc608\uc694?");
    if(h.wet)way(Dry,L"Anywhere I can dry off?",L"\uc5b4\ub514 \ubab8 \uc880 \ub9d0\ub9b4 \ub370 \uc5c6\uc5b4\uc694?");
    if(h.arrived>=0 && !t.turns && (h.working || h.seat==Stop || h.seat==Queue) && !h.sad && !times(t,{Setting,h.seat},Since))
        add(Ask,{Setting,h.seat},Since,h.working?"at work":"waiting",h.working?(ko?L"\uc77c\ud55c \uc9c0 \uc624\ub798\ub418\uc168\uc5b4\uc694?":L"Been on long?"):(ko?L"\uc5ec\uae30 \uc624\ub798 \uacc4\uc168\uc5b4\uc694?":L"Have you been here long?"));
    if(h.working && h.seat!=Street && !h.sad && !t.ease && !times(t,{Weather,uint32_t(h.minute/60)},What))
        add(Remark,{Weather,uint32_t(h.minute/60)},What,"at work, weather",h.rain?(ko?L"\ube44\uac00 \uaf64 \uc624\ub124\uc694.":L"Bit wet today."):
            (ko?L"\uc624\ub298 \ub0a0\uc528\ub294 \uc880 \uc5b4\ub54c\uc694?":L"How's the weather been?"));
    if(h.seat!=Street && !h.sad && !times(t,{Setting,h.seat},What) && !times(t,{Setting,h.seat},Since) && !(h.seat==Stop && h.arrived>=0)){
        const auto* s=pick(t,"row passes_time remark");
        add(Remark,{Setting,h.seat},What,seat(h.seat),s);
    }
    if(h.working && t.ease && h.leaving>=0 && !times(t,{Plan,0},When))
        add(Ask,{Plan,0},When,"at work",ko?L"\uc5b8\uc81c\ucbe4 \uc77c \ub05d\ub098\uc138\uc694?":L"When do you finish?");
    if(!h.visiting && h.age>=13)way(Telephone,L"Is there a telephone near here?",L"\uadfc\ucc98\uc5d0 \uacf5\uc911\uc804\ud654 \uc788\uc5b4\uc694?");
    if(!h.clock && !times(t,{Plan,Clock},When)){
        const auto* clock=pick(t,"row asks_time ask.when");
        add(Ask,{Plan,Clock},When,"no clock",clock?clock:ko?child?L"\uc9c0\uae08 \uba87 \uc2dc\uc57c?":L"\uc9c0\uae08 \uba87 \uc2dc\uc608\uc694?":L"Have you got the time?");
    }
    return n;
}
MoveOn understand(const Talk& t,const wchar_t* raw){
    wchar_t s[244];put(s,raw);
    for(auto& c:s)if(c>=L'A' && c<=L'Z')c=wchar_t(c+32);
    auto has=[&](const wchar_t* sub){return std::wcsstr(s,sub)!=nullptr;};
    MoveOn x{Ask,t.hand[0],What,Unsaid,"typed",{}};
    put(x.words,raw);
    // A typed acknowledgement refers to the last claim in either language,
    // even if only one translation happens to match the wording of a row.
    if(t.line.claim>=0 && t.open==NoAspect && (has(L"thank you") || has(L"thanks") || has(L"\uace0\ub9c8") || has(L"\uac10\uc0ac"))){
        const auto& c=t.claims[t.line.claim];
        x.move=Thank;x.topic=c.topic;x.aspect=c.aspect;return x;
    }
    MoveOn offered[4];int n=rows(t,offered);
    for(int i=0;i<n;++i)if(!std::wcscmp(raw,offered[i].words))return offered[i];
    const auto is=[&](const wchar_t* a){
        const auto len=std::wcslen(a);
        return !std::wcsncmp(s,a,len) && (!s[len] || (!s[len+1] && std::wcschr(L".!",s[len])!=nullptr));
    };
    if(t.open!=NoAspect && n>0){
        if(t.open==Who && eq(t.here.purpose,"autograph") && (is(L"i am") || is(L"\ub9de\uc544\uc694")))return offered[0];
        if(is(L"no") || is(L"no thanks") || is(L"\uc544\ub2c8\uc694") || is(L"\uc544\ub1e8") || is(L"\uc2eb\uc5b4\uc694"))return offered[n-1];
        if(t.open!=Why && (is(L"yes") || is(L"sure") || is(L"of course") || is(L"\ub124") || is(L"\uc608")))return offered[0];
    }
    if(!s[0] || is(L"...") || is(L"\u2026"))x.move=Pause;
    else if(has(L"bye") || has(L"\uc548\ub155\ud788"))x.move=Close;
    else if(has(L"asked you the way") || has(L"\uae38\uc744 \ubb3c\uc5b4\ubd24")){x.move=Tell;x.value=Confirm;}
    else if(has(L"phone") || has(L"\uc804\ud654")){x.topic={Place,Telephone};x.aspect=Where;}
    else if(has(L"cup of tea") || has(L"\ucc28 \ub9c8\uc2e4")){x.topic={Place,Tea};x.aspect=Where;}
    else if(has(L"post this") || has(L"post a letter") || has(L"\ud3b8\uc9c0 \ubd80\uce58") || has(L"postbox") || has(L"post box") || has(L"\uc6b0\uccb4\ud1b5")){x.topic={Place,PostBox};x.aspect=Where;}
    else if(has(L"post office") || has(L"\uc6b0\uccb4\uad6d")){x.topic={Place,PostOffice};x.aspect=Where;}
    else if(has(L"railway station") || has(L"underground station") || has(L"the station") || has(L"\uc5ed\uc774") || has(L"\uae30\ucc28\uc5ed")){x.topic={Place,Station};x.aspect=Where;}
    else if(has(L"chemist") || has(L"pharmacy") || has(L"\uc57d\uad6d")){x.topic={Place,Chemist};x.aspect=Where;}
    else if(has(L"doctor") || has(L"\ubcd1\uc6d0")){x.topic={Place,Doctor};x.aspect=Where;}
    else if(has(L"got the time") || has(L"what time") || has(L"\uba87 \uc2dc") || has(L"\uba87\uc2dc")){x.topic={Plan,Clock};x.aspect=When;}
    else if(has(L"your name") || has(L"\uc131\ud568") || has(L"\uc774\ub984")){x.topic={Person,t.here.citizen};x.aspect=Who;}
    else if(has(L"born") || has(L"\uace0\ud5a5")){x.topic={Person,t.here.citizen};x.aspect=Where;}
    else if(has(L"family") || has(L"\uac00\uc871")){x.topic={Relation,t.here.citizen};x.aspect=Who;}
    else if(has(L"your job") || has(L"do you do") || has(L"\ubb34\uc2a8 \uc77c \ud558")){x.topic={Person,t.here.citizen};x.aspect=What;}
    else if(has(L"off to") || has(L"\uc5b4\ub514 \uac00")){x.topic={Plan,0};x.aspect=Where;}
    else if(has(L"lara") || has(L"croft") || has(L"\ub77c\ub77c") || has(L"\ud06c\ub85c\ud504\ud2b8"))x.topic={Exploit,0};
    else if((has(L"i slipped") || has(L"\ubbf8\ub044\ub7ec\uc84c\uc5b4\uc694")) && t.hand[0].kind==Event && eq(t.here.event,"into_the_water")){x.move=Explain;x.value=Slipped;x.aspect=Why;}
    else if((has(L"was hot") || has(L"\ub354\uc6cc")) && t.hand[0].kind==Event && eq(t.here.event,"into_the_water")){x.move=Explain;x.value=Hot;x.aspect=Why;}
    else if(has(L"i'm fine") || has(L"\uad1c\ucc2e\uc544\uc694.")){x.move=Tell;x.value=Fine;x.aspect=HowIs;}
    else if(has(L"sorry to hear") || has(L"\uc18d\uc0c1\ud558\uc2dc"))x.move=React;
    else if((has(L"looking for") || has(L"\ucc3e\ub290\ub77c")) && eq(t.here.event,"stands_on_it")){x.move=Explain;x.value=Looking;x.aspect=Why;}
    else if(has(L"thanks") || has(L"thank you") || has(L"\uace0\ub9c8") || has(L"\uac10\uc0ac"))x.move=Thank;
    else if(has(L"again") || has(L"once more") || has(L"\ub2e4\uc2dc") || has(L"\ud55c \ubc88 \ub354")){
        if(question(t.last.move))return t.last;
        x.topic={Small,hash(s)};
    }else if(has(L"sorry") || has(L"\uc8c4\uc1a1") || has(L"\ubbf8\uc548")){
        x.move=t.here.sad?React:Apologise;x.value=x.move==React?Unsaid:Sorry;
    }else if(has(L"can i help") || has(L"\ub3c4\uc640")){x.move=Offer;x.value=Help;}
    else if(has(L"weather") || has(L"\ub0a0\uc528"))x.topic={Weather,uint32_t(t.here.minute/60)};
    else if(has(L"who told") || has(L"how do you know") || has(L"\ub4e4\uc73c") || has(L"\uc5b4\ub5bb\uac8c \uc54c"))x.aspect=HowKnown;
    else if(has(L"are you sure") || has(L"really") || has(L"\uc815\ub9d0") || has(L"\ud655\uc2e4")){x.aspect=True;x.move=Doubt;}
    else if((has(L"been here long") || has(L"\uc624\ub798 \uacc4") || has(L"been on long") || has(L"\uc77c\ud55c \uc9c0 \uc624\ub798")) && (t.here.seat!=Street || t.here.working)){
        x.topic={Setting,t.here.seat};x.aspect=Since;
    }
    else if(has(L"since") || has(L"how long") || has(L"\uc5b8\uc81c\ubd80\ud130"))x.aspect=Since;
    else if(has(L"what now") || has(L"next") || has(L"will you") || has(L"\ud558\uc2e4"))x.aspect=Next;
    else if(has(L"all right") || has(L"how is") || has(L"\uad1c\ucc2e") || has(L"\uc5b4\ub5a0")){x.aspect=HowIs;if(x.topic.kind==None)x.topic={Matter,t.here.citizen};}
    else if(has(L"why") || has(L"\uc65c"))x.aspect=Why;
    else if(has(L"whose") || has(L"\ub204\uad6c \uac70"))x.aspect=Whose;
    else if(has(L"who did") || has(L"\ub204\uac00"))x.aspect=ByWhom;
    else if(has(L"who") || has(L"\ub204\uad6c"))x.aspect=Who;
    else if(has(L"when") || has(L"\uc5b8\uc81c"))x.aspect=When;
    else if(has(L"where is the ") || has(L"where's the ") || has(L"\uc5b4\ub514\uc5d0 \uc788\uc5b4") || has(L"\uc5b4\ub514 \uc788")){
        x.topic={Small,hash(s)};x.aspect=Where;
    }
    else if(has(L"where") || has(L"\uc5b4\ub514"))x.aspect=Where;
    else if(has(L"happen") || has(L"\ubb34\uc2a8 \uc77c"))x.topic=t.here.visible.kind==None?t.hand[0]:t.here.visible;
    else x.topic={Small,hash(s)};
    if(x.topic.kind==None && question(x.move)){
        if(t.here.visible.kind!=None)x.topic=t.here.visible;
        else if(t.here.shared.kind!=None)x.topic=t.here.shared;
        else x.topic={Small,hash(s)};
    }
    return x;
}
void hear(Talk& t,const MoveOn& x){
    if(t.ended!=Going || !t.herTurn)return;
    t.last=x; t.herTurn=false;t.repeat=0;
    keep(t,x.move,x.topic,x.aspect,true);
    push(t,x.topic);
    if(!question(x.move))return;
    int i=0;
    while(i<t.count && !(x.topic==t.asked[i].topic && x.aspect==t.asked[i].aspect))++i;
    if(i==t.count){
        if(i==48){--t.count;--i;}
        t.asked[t.count++]={x.topic,x.aspect,0,0};
    }
    auto& r=t.asked[i];
    if(r.times<255)++r.times;
    t.repeat=r.times;
    r.minute=uint32_t(t.here.minute);
    const Count front=r;
    for(;i>0;--i)t.asked[i]=t.asked[i-1];
    t.asked[0]=front;
}
void end(Talk& t,End reason){if(t.ended==Going)t.ended=reason;t.open=NoAspect;}
namespace {
const Claim* lastClaim(const Talk& t,Topic topic,Aspect a=NoAspect){
    for(int i=t.n-1;i>=0;--i)if(t.claims[i].topic==topic && (a==NoAspect || t.claims[i].aspect==a))return t.claims+i;
    return nullptr;
}
bool lookup(Talk& t,Claim& c){
    const auto& x=t.last;
    c.topic=x.topic;c.aspect=x.aspect;
    if(const auto* old=lastClaim(t,x.topic,x.aspect)){c=*old;return true;}
    const bool ko=t.here.ko;
    const auto& h=t.here;
    if(x.topic.kind==Setting && x.aspect==Since && h.arrived>=0 && (h.seat!=Street || h.working)){
        const int came=h.working && h.came>=0?h.came:h.arrived;
        int elapsed=int(h.minute)%1440-came;
        if(elapsed<0)elapsed+=1440;
        const int back=int(h.minute)%1440-h.arrived;
        c.source=Self;
        if(h.arrived-came>=20 && back>=0 && back<20)put(c.words,ko?L"\uc26c\ub2e4\uac00 \ubc29\uae08 \ub4e4\uc5b4\uc654\uc5b4\uc694.":L"Just back from my break.");
        else if(h.working && came<570 && h.minute-int(h.minute/1440)*1440.>=750 && h.seed%3==0)put(c.words,ko?L"\uc544\uce68\ubd80\ud130\uc694.":L"Since this morning.");
        else if(elapsed<4)put(c.words,ko?L"\uc774\uc81c \ub9c9 \uc654\uc5b4\uc694.":L"Only just got here.");
        else if(elapsed<9)put(c.words,ko?L"\ud55c \uc624 \ubd84 \ub410\uc5b4\uc694.":L"Five minutes or so.");
        else if(elapsed<13)put(c.words,ko?L"\uc2ed \ubd84\ucbe4\uc694.":L"Ten minutes, give or take.");
        else if(elapsed<19)put(c.words,ko?L"\ud55c \uc2ed\uc624 \ubd84 \ub410\uc5b4\uc694.":L"About a quarter of an hour.");
        else if(elapsed<25)put(c.words,ko?L"\uc774\uc2ed \ubd84\uc740 \ub410\uc744\uac78\uc694.":L"Must be twenty minutes.");
        else if(elapsed<38)put(c.words,ko?L"\ubc18 \uc2dc\uac04\ucbe4 \ub410\uc5b4\uc694.":L"Half an hour, I'd say.");
        else if(elapsed<52)put(c.words,ko?L"\ud55c \uc0ac\uc2ed\uc624 \ubd84 \ub410\uc5b4\uc694.":L"Three quarters of an hour.");
        else if(elapsed<75)put(c.words,ko?L"\ud55c \uc2dc\uac04\ucbe4\uc694.":L"About an hour.");
        else{
            wchar_t start[32];time_words(start,ko,h.working?(came+7)/15*15:(came+2)/5*5);
            if(ko){
                if(auto* p=std::wcsstr(start,L"\uc774\uc694."))*p=0;
                if(auto* p=std::wcsstr(start,L"\uc608\uc694."))*p=0;
                std::swprintf(c.words,192,L"%ls\ubd80\ud130\uc694.",start);
            }else{
                start[0]+=32;std::swprintf(c.words,192,L"Since %ls",start);
            }
        }
        if(h.seat==Stop && elapsed<4 && !h.working){
            c.next=What;
            put(c.ask,ko?L"\uadf8\ub7fc \ubc84\uc2a4\uac00 \uc9c0\ub098\uac14\ub294\uc9c0\ub294 \ubaa8\ub974\uc2dc\uaca0\ub124\uc694?":L"Then you wouldn't know if I've missed it?");
        }else if(h.leaving>=0){
            c.leads={Plan,0};c.next=When;
            put(c.ask,h.working?(ko?L"\uba87 \uc2dc\uc5d0 \ud1f4\uadfc\ud558\uc138\uc694?":h.tal>50?L"When are you off?":L"What time do you finish?"):
                h.seat==Stop?(ko?L"\uc5b8\uc81c\ucbe4 \uac00\uc154\uc57c \ub3fc\uc694?":L"When do you need to be off?"):
                h.rain?(ko?L"\ube44 \uadf8\uce60 \ub54c\uae4c\uc9c0 \uae30\ub2e4\ub9ac\uc2dc\uac8c\uc694?":L"Waiting for it to clear?"):
                (ko?L"\uc5b8\uc81c\uae4c\uc9c0 \uacc4\uc2e4 \uac70\uc608\uc694?":L"How long can you stay?"));
        }
        return true;
    }
    if(x.topic.kind==Event && x.aspect==Why && t.priorTopic==x.topic && (t.prior==Hot || t.prior==Slipped)){
        c.source=t.toldBy==t.here.citizen?Herself:Told;c.from=t.toldBy;
        const auto why=t.prior==Hot?(ko?L"\ub354\uc6cc\uc11c\uc694":L"she was hot"):(ko?L"\ubbf8\ub044\ub7ec\uc838\uc11c\uc694":L"she slipped");
        if(c.source==Herself)put(c.words,t.prior==Hot?(ko?L"\ub354\uc6e0\ub2e4\uba74\uc11c\uc694.":L"You said you were hot."):(ko?L"\ubbf8\ub044\ub7ec\uc84c\ub2e4\uba74\uc11c\uc694.":L"You said you slipped."));
        else if(!wording(t,"say tell.why event",c.words,192,{{"why",why}}))put(c.words,why);
        return true;
    }
    if(x.topic==Topic{Setting,Stop} && x.aspect==What && lastClaim(t,x.topic,Since)){
        c.source=Self;
        put(c.words,ko?L"\ub124, \uc800\ubcf4\ub2e4 \uba3c\uc800 \uc9c0\ub098\uac14\uc73c\uba74 \ubaa8\ub974\uc8e0.":L"Not if it went before I got here.");
        return true;
    }
    if(x.topic.kind==Place && x.aspect==When){
        auto* prev=lastClaim(t,x.topic,Where);
        if(!prev || prev->change<0)return false;
        c.source=Knows;
        if(!prev->opensInDays)due_at(c.words,ko,prev->change,false);
        else{
            wchar_t time[192];due_at(time,ko,prev->change,false);
            if(ko){
                if(prev->opensInDays==1)std::swprintf(c.words,192,L"\ub0b4\uc77c %ls",time);
                else std::swprintf(c.words,192,L"%d\uc77c \ub4a4 %ls",prev->opensInDays,time);
            }else{
                time[0]+=32;
                if(prev->opensInDays==1)std::swprintf(c.words,192,L"Tomorrow, %ls",time);
                else std::swprintf(c.words,192,L"In %d days, %ls",prev->opensInDays,time);
            }
        }
        return true;
    }
    if(x.topic==Topic{Plan,0} && (h.working || x.move==Follow) && t.here.leaving>=0 && x.aspect==When && t.ease){
        c.source=Self;
        const int until=h.working && h.off>=0?h.off:h.leaving;
        int left=until-int(h.minute)%1440;
        if(left<0)left+=1440;
        if(left<=5)put(c.words,ko?L"\uc774\uc81c \uac00 \ubd10\uc57c \ub3fc\uc694.":L"Any minute now.");
        else if(!h.working && left<=30){
            int minutes=(left+2)/5*5;
            if(ko)std::swprintf(c.words,192,L"\ud55c %d\ubd84 \ub354 \uc788\ub2e4 \uac00\ub824\uace0\uc694.",minutes);
            else if(minutes==10)put(c.words,h.rain?L"I'll give it ten minutes.":L"Another ten minutes.");
            else if(minutes==15)put(c.words,L"Another quarter of an hour.");
            else std::swprintf(c.words,192,L"About %d minutes from now.",minutes);
        }else due_at(c.words,ko,h.working && left>20?(until+7)/15*15:until,!h.working);
        if(!h.working && h.rain && left>5 && left<=30 && h.pat<40)wcscat_s(c.words,ko?L" \uadf8 \uc774\uc0c1\uc740 \ubabb \uae30\ub2e4\ub824\uc694.":L" No longer.");
        if(h.working && left<=20 && left>5)wcscat_s(c.words,ko?L" \ub2e4 \ub05d\ub098 \uac00\uc694.":L" Nearly there.");
        if(h.working && h.arrived>=0 && !lastClaim(t,{Setting,h.seat},Since)){
            c.next=Since;
            put(c.ask,ko?L"\uba87 \uc2dc\ubd80\ud130 \uc77c\ud558\uc168\uc5b4\uc694?":L"What time did you start?");
        }
        return true;
    }
    if(x.topic==Topic{Plan,0} && t.here.working && t.here.arrived>=0 && x.aspect==Since){
        c.source=Self;
        wchar_t time[32];time_words(time,ko,((h.came>=0?h.came:h.arrived)+7)/15*15);
        if(ko){
            if(auto* p=std::wcsstr(time,L"\uc774\uc694."))*p=0;
            if(auto* p=std::wcsstr(time,L"\uc608\uc694."))*p=0;
            std::swprintf(c.words,192,L"%ls\ucbe4\uc5d0 \uc654\uc5b4\uc694.",time);
        }else{
            if(*time>=L'A' && *time<=L'Z')*time+=32;
            std::swprintf(c.words,192,L"About %ls",time);
        }
        return true;
    }
    if(x.topic.kind==Place && x.topic==t.here.shared && x.aspect==What && !lastClaim(t,x.topic)){
        c.source=Self;
        if(x.topic.id==Telephone){
            const wchar_t* en[]={L"The phone box! Did you find it?",L"You were after a phone. Any luck?",L"Yes. Did you find that phone box?",L"You needed a phone, didn't you? Find one?"};
            const wchar_t* kr[]={L"\uc544, \uacf5\uc911\uc804\ud654! \ucc3e\uc73c\uc168\uc5b4\uc694?",L"\uadf8\ub54c \uacf5\uc911\uc804\ud654 \ubb3c\uc5b4\ubcf4\uc168\uc8e0? \ucc3e\uc73c\uc168\uc5b4\uc694?",L"\ub124. \uadf8\ub54c \uacf5\uc911\uc804\ud654\ub294 \ucc3e\uc73c\uc168\uc5b4\uc694?",L"\uacf5\uc911\uc804\ud654 \ubb3c\uc5b4\ubcf4\uc168\uc8e0? \ucc3e\uae34 \ud558\uc168\uc5b4\uc694?"};
            put(c.words,(ko?kr:en)[t.here.seed%4]);
        }
        else if(x.topic.id==Dry)put(c.words,ko?L"\ube44 \ud53c\ud560 \ub370 \ucc3e\uc73c\uc168\uc8e0?":L"You were looking for somewhere dry.");
        else put(c.words,ko?L"\uae38 \ubb3c\uc5b4\ubcf4\uc168\uc796\uc544\uc694.":L"You asked me the way.");
        return true;
    }
    const auto* p=lastClaim(t,x.topic);
    if(p && (x.aspect==HowKnown || x.aspect==True)){
        c.source=p->source;c.sure=p->sure;c.from=p->from;
        if(x.aspect==True)put(c.words,c.sure>=90?(ko?L"\ub124, \ud655\uc2e4\ud574\uc694.":L"Yes, quite sure."):(ko?L"\uc7a5\ub2f4\uc740 \ubabb \ud574\uc694.":L"I wouldn't swear to it."));
        else if(c.source==Saw)put(c.words,ko?L"\uc81c\uac00 \ubd24\uc5b4\uc694.":L"I saw it.");
        else if(c.source==Heard)put(c.words,ko?L"\uc18c\ub9ac\ub9cc \ub4e4\uc5c8\uc5b4\uc694.":L"I heard it, that's all.");
        else if(c.source==Herself)put(c.words,ko?L"\uc9c1\uc811 \ub9d0\uc500\ud558\uc168\uc796\uc544\uc694.":L"You told me.");
        else if(c.source==Paper)put(c.words,ko?L"\uc2e0\ubb38\uc5d0 \ub0ac\uc5b4\uc694.":L"It was in the paper.");
        else if(c.source==Broadcast)put(c.words,ko?L"\ub274\uc2a4\uc5d0 \ub098\uc654\uc5b4\uc694.":L"On the news.");
        else if(c.source==Guesses)put(c.words,ko?L"\uadf8\ub0e5 \uc9d0\uc791\uc774\uc8e0.":L"Only guessing.");
        if(*c.words)return true;
    }
    return t.facts.get && t.facts.get(t.facts.user,x.topic,x.aspect,c) && *c.words;
}
void speak(Talk& t){
    const auto& h=t.here;
    const bool ko=h.ko;
    auto& l=t.line;
    const auto& x=t.last;
    const auto say=[&](Move m,const wchar_t* en,const wchar_t* kr,const char* why){
        l.move=m;l.because=why;put(l.words,ko?kr:en);
    };
    const auto trace=[&](Value v,int trust){if(t.facts.trace)t.facts.trace(t.facts.user,v,trust);};
    const auto close=[&](End reason){
        end(t,reason);
        say(Close,L"Right. I'd best be off.",L"\uc800 \uc774\uc81c \uac00 \ubcfc\uac8c\uc694.","nothing more");
    };
    if(x.move==Close){
        auto line=voice(t,{{L"Bye, then.",L"\uc548\ub155\ud788 \uac00\uc138\uc694."},{L"Cheerio.",L"\uc798 \uac00\uc138\uc694."},{L"See you.",L"\ub610 \ubd2c\uc694."},{L"Right you are.",L"\uc544, \ub124."},{L"Take care.",L"\uc870\uc2ec\ud788 \uac00\uc138\uc694."},{L"Bye.",L"\ub124, \ub4e4\uc5b4\uac00\uc138\uc694."},{L"All right, then.",L"\ub124, \uadf8\ub7fc\uc694."}});
        say(Close,line,line,"goodbye");end(t,Answered);return;
    }
    if(x.move==Pause){
        if(t.turns==1 && !t.askedBack){
            t.askedBack=true;
            if(auto* line=pick(t,"say ask.what_next none"))say(Ask,line,line,"waiting for her");
            else say(Ask,L"Did you want something?",L"\ubb34\uc2a8 \uc77c\uc774\uc138\uc694?","waiting for her");
            return;
        }
        if(t.last.value==Unsaid && (t.turns>1 || !t.ease)){
            auto line=pick(t,"end nothing_open");
            if(h.seat==Bench && h.rain)say(Close,L"Mind you don't sit in the wet.",L"\uc816\uc740 \ub370 \uc549\uc9c0 \uc54a\uac8c \uc870\uc2ec\ud574\uc694.","rain on the bench");
            else if(h.working)say(Close,L"I'll get on, then.",L"\uadf8\ub7fc \uc77c \uc880 \ud560\uac8c\uc694.","back to work");
            else if(line)say(Close,line,line,"no answer");
            else say(Close,L"Right, then.",L"\uadf8\ub7fc \uc804 \uc774\ub9cc\uc694.","no answer");
            end(t,NothingOpen);return;
        }
        say(Pause,L"Mm?",L"\ub124?","pause");return;
    }
    if(x.move==Refuse || x.value==No){
        t.said=No;t.about=x.topic;trace(No,0);
        say(React,L"Oh. All right.",L"\uc544, \ub124. \uc54c\uaca0\uc5b4\uc694.","declined");end(t,Refused);return;
    }
    if(t.open!=NoAspect && question(x.move) && t.repeat<2 && !t.noticed){
        t.noticed=true;
        say(Remind,L"You haven't said.",L"\uc544\uc9c1 \ub300\ub2f5 \uc548 \ud558\uc168\ub294\ub370\uc694.","unanswered question");return;
    }
    t.open=NoAspect;
    if((t.stage==17 || t.stage==18) && x.value==Confirm){
        if(t.stage==17 && h.rain)say(React,L"Plenty of that to watch.",L"\uc6d0 \uc5c6\uc774 \ubcf4\uc2dc\uaca0\ub124\uc694.","her answer, still raining");
        else say(React,L"Well, now you've got me wondering.",L"\ub4e3\uace0 \ubcf4\ub2c8 \uc800\ub3c4 \uad81\uae08\ud558\ub124\uc694.","her answer");
        end(t,Answered);return;
    }
    if(t.stage==16 && x.value==Confirm){
        if(x.topic.id==Tea)say(React,L"Thirsty, were you?",L"\ubaa9\uc774 \ub9ce\uc774 \ub9c8\ub974\uc168\ub098 \ubd10\uc694.","two cups");
        else if(x.topic.id==Station)say(React,L"Still counts!",L"\ud0d4\uc73c\uba74 \ub410\uc8e0!","just in time");
        else if(x.topic.id==PostBox)say(React,L"Over to the postman, then.",L"\uc774\uc81c \uc6b0\uccb4\ubd80\ud55c\ud14c \ub2ec\ub838\ub124\uc694.","posted");
        else if(x.topic.id==PostOffice)say(React,L"Oh, good. I did wonder.",L"\uc544, \ub2e4\ud589\uc774\ub124\uc694. \uad81\uae08\ud588\uac70\ub4e0\uc694.","open after all");
        else if(x.topic.id==Telephone && h.working)say(React,L"Good. Sorry, I'm on duty.",L"\uc798\ub410\ub124\uc694. \uc8c4\uc1a1\ud55c\ub370 \uc9c0\uae08 \uadfc\ubb34 \uc911\uc774\ub77c\uc11c\uc694.","found it, back to work");
        else say(React,L"Good. I'm glad.",L"\uc544, \uc798\ub410\ub124\uc694.","found it");
        end(t,Answered);return;
    }
    if(t.stage>=11 && t.stage<=15 && x.value==Confirm){
        const wchar_t* en[]={L"This way, then.",L"Good. Get yourself dry.",L"Ah. Thought so.",L"Hope you feel better.",L"Mind how you go."};
        const wchar_t* kr[]={L"\uc774\ucabd\uc774\uc5d0\uc694.",L"\uc5bc\ub978 \uac00\uc11c \uc880 \ub9d0\ub9ac\uc138\uc694.",L"\uc544, \uc5b4\uca50\uc9c0.",L"\uc5bc\ub978 \ub098\uc73c\uc138\uc694.",L"\uc870\uc2ec\ud788 \uac00\uc138\uc694."};
        if(t.stage==11 && t.n)t.lead=t.claims[t.n-1].destination;
        say(React,en[t.stage-11],kr[t.stage-11],"answer to his question");end(t,Answered);return;
    }
    if(t.stage==10 && x.value==Confirm){
        t.stage=0;
        say(React,L"Easy to lose your way here.",L"\uc5ec\uae30 \uae38\uc774 \uc880 \ud5f7\uac08\ub824\uc694.","not familiar with the area");
        end(t,Answered);return;
    }
    if(eq(h.purpose,"autograph")){
        if(x.value==Confirm && !t.stage && x.move==Yes){
            t.stage=1;t.open=Next;
            say(Request,L"Could you sign this for me?",L"\uc5ec\uae30 \uc0ac\uc778 \uc880 \ud574 \uc8fc\uc2e4\ub798\uc694?","recognised and confirmed");
            if(auto s=pick(t,"come autograph request");s && std::wcschr(s,L'?'))put(l.words,s);
            return;
        }
        if(x.value==Signed && x.move==Grant && t.stage==1){
            t.said=Signed;t.about=x.topic;trace(Signed,1);
            say(Thank,L"Oh, thanks. Thank you.",L"\uc640, \uc9c4\uc9dc \uac10\uc0ac\ud569\ub2c8\ub2e4.","signed");
            if(auto s=pick(t,"come autograph thank"))put(l.words,s);
            end(t,Answered);return;
        }
    }
    if(x.move==Accept && t.stage==1 && eq(h.event,"stands_on_it")){
        t.stage=2;t.open=Why;
        say(Ask,L"What were you doing up there?",L"\uac70\uae30\uc11c \ubb50 \ud558\uc168\uc5b4\uc694?","agreed to get down");return;
    }
    if(x.move==Apologise){
        t.said=Sorry;t.about=x.topic;trace(Sorry,h.wronged || eq(h.purpose,"that_is_mine")?1:0);t.here.wronged=false;
        if(eq(h.event,"stands_on_it")){
            t.stage=1;t.open=Next;
            say(Order,L"Well, get down, then!",L"\uadf8\ub7fc \uc5bc\ub978 \ub0b4\ub824\uc624\uc138\uc694!","owner, still on it");return;
        }
        say(Forgive,L"All right. No harm done.",L"\uad1c\ucc2e\uc544\uc694.","apology");end(t,Answered);return;
    }
    if(x.move==Tell || x.move==Explain){
        if(t.n<48){
            Claim& c=t.claims[t.n++];
            c.topic=x.topic;c.aspect=x.aspect;c.her=true;c.source=Herself;c.value=x.value;put(c.words,x.words);
        }
        if(x.value==Fine && eq(h.event,"into_the_water")){
            t.said=Fine;t.about=x.topic;
            t.open=Why;say(Ask,L"What did you go in for?",L"\uadfc\ub370 \uc65c \ub4e4\uc5b4\uac00\uc168\uc5b4\uc694?","safe, why still open");return;
        }
        if(x.value==Confirm && x.topic.kind==None && t.stage==19){
            say(React,L"Sorry. I'm hopeless with faces.",L"\ubbf8\uc548\ud574\uc694. \uc5bc\uad74\uc744 \uc601 \ubabb \uc678\uc6cc\uc11c\uc694.","cannot recall directions");end(t,Answered);return;
        }
        const Value old=t.prior;
        t.said=x.value;t.about=x.topic;
        if(old!=Unsaid && old!=x.value && t.priorTopic==x.topic && (old==Hot || old==Slipped) && (x.value==Hot || x.value==Slipped)){
            if(!t.conflict)trace(x.value,-4);
            t.conflict=true;t.open=Why;
            if(old==Hot)say(Insist,L"I thought you said you were hot.",L"\ub354\uc6cc\uc11c \uadf8\ub7ac\ub2e4\uace0 \ud558\uc168\ub2e4\ub358\ub370\uc694.","two accounts of the same deed");
            else say(Insist,L"I thought you said you slipped.",L"\ubbf8\ub044\ub7ec\uc84c\ub2e4\uace0 \ud558\uc168\ub2e4\ub358\ub370\uc694.","two accounts of the same deed");
            if(t.toldBy==h.citizen){
                const auto* claim=old==Hot?(ko?L"\ub354\uc6cc\uc11c \uadf8\ub7ac\uc5b4\uc694":L"you were hot"):(ko?L"\ubbf8\ub044\ub7ec\uc84c\uc5b4\uc694":L"you slipped");
                wording(t,"say tell.what her_claim",l.words,256,{{"her_claim",claim}});
            }
            return;
        }
        trace(x.value,0);
        if(x.value==Confirm && x.topic.kind==Place){
            if(h.working)say(React,L"Good. Glad you found it.",L"\ub124, \uc798 \ucc3e\uc73c\uc168\ub2e4\ub2c8 \ub2e4\ud589\uc774\uc5d0\uc694.","found it");
            else if(h.tal<40)say(React,L"Good.",L"\uc798\ub410\ub124\uc694.","found it");
            else if(h.war>55)say(React,L"Oh, I'm glad.",L"\uc544\uc720, \uc798\ub410\uc5b4\uc694.","found it");
            else say(React,L"Oh, good.",L"\uc544, \ub2e4\ud589\uc774\ub124\uc694.","found it");
        }
        else if(t.conflict)say(React,L"That's what I heard.",L"\uc800\ub3c4 \uadf8\ub807\uac8c \ub4e4\uc5c8\uc5b4\uc694.","corrected");
        else if(x.value==Hot)say(React,L"Hot. Right.",L"\ub354\uc6cc\uc11c. \uc544, \ub124.","her answer");
        else if(x.value==Looking && !h.onCar)say(React,L"From up there?",L"\uac70\uae30 \uc62c\ub77c\uac00\uc11c\uc694?","her answer");
        else if(x.value==Looking)say(React,L"On my roof?",L"\uc81c \ucc28 \uc9c0\ubd95\uc5d0\uc11c\uc694?","her answer");
        else say(React,L"Oh, I see.",L"\uc544, \uadf8\ub7ac\uc5b4\uc694?","her answer");
        end(t,Answered);return;
    }
    if(x.move==Offer || x.move==Grant){
        const bool can=x.move==Grant || (x.topic.kind==Matter && t.ease && !h.suspicious);
        if(can){t.said=Help;t.about=x.topic;say(Accept,L"Would you? Oh, thanks.",L"\uadf8\ub798 \uc8fc\uc2dc\uaca0\uc5b4\uc694? \uace0\ub9c8\uc6cc\uc694.","offer and known need");trace(Help,2);}
        else say(Decline,L"No, I'm all right. Thanks.",L"\uc544\ub2c8\uc5d0\uc694. \uad1c\ucc2e\uc544\uc694.","offer declined");
        end(t,Answered);return;
    }
    if(x.move==Thank){
        if(x.topic==Topic{Plan,0} && h.working){
            const int came=h.came>=0?h.came:h.arrived,until=h.off>=0?h.off:h.leaving;
            if(came>=0 && int(h.minute)%1440-came<10)say(WaveOff,L"Time I made a start, anyway.",L"\uc774\uc81c \uc2ac\uc2ac \uc2dc\uc791\ud574\uc57c\uc8e0.","only just started");
            else if(until-int(h.minute)%1440<=20)say(WaveOff,L"Not that I'm counting.",L"\uc2dc\uacc4\ub9cc \ubcf4\ub294 \uac74 \uc544\ub2c8\uace0\uc694.","shift nearly over");
            else if(until-came>=420)say(WaveOff,L"Long day.",L"\ud558\ub8e8\uac00 \uae30\ub124\uc694.","long shift");
            else say(WaveOff,L"Well, back to it.",L"\uadf8\ub7fc \ub2e4\uc2dc \uc77c\ud558\ub7ec \uac08\uac8c\uc694.","still on duty");
            end(t,Answered);return;
        }
        if(x.topic==Topic{Plan,0} && h.rain){
            say(WaveOff,L"Hope it lets up.",L"\ube44\uac00 \uc880 \uadf8\uccd0\uc57c \ud560 \ud150\ub370\uc694.","rain before leaving");
            end(t,Answered);return;
        }
        if(x.topic.kind==Place && !lastClaim(t,x.topic)){
            say(WaveOff,L"Sorry I couldn't help.",L"\ub3c4\uc6c0\uc774 \ubabb \ub3fc\uc11c \uc8c4\uc1a1\ud574\uc694.","no directions given");
            end(t,Answered);return;
        }
        const auto* welcome=x.topic.kind==Place?pick(t,"say wave_off place"):nullptr;
        if(welcome)say(WaveOff,welcome,welcome,"directions given");
        else if(h.tal<35)say(WaveOff,L"Mm.",L"\ub124.","thanks");
        else if(h.war>65)say(WaveOff,L"Any time.",L"\uc544\uc720, \ubb58\uc694.","thanks");
        else if(h.working)say(WaveOff,L"You're welcome.",L"\ub124, \uc548\ub155\ud788 \uac00\uc138\uc694.","thanks");
        else {
            auto line=voice(t,{{L"That's all right.",L"\uc544\ub2c8\uc5d0\uc694."},{L"Not at all.",L"\ubcc4\ub9d0\uc500\uc744\uc694."},{L"Pleasure.",L"\ubb58\uc694."},{L"No trouble.",L"\uad1c\ucc2e\uc544\uc694."},{L"You're welcome.",L"\ucc9c\ub9cc\uc5d0\uc694."},{L"No bother.",L"\uc774 \uc815\ub3c4\uc57c \ubb50."},{L"That's OK.",L"\ub124."}});
            say(WaveOff,line,line,"thanks");
        }
        end(t,Answered);return;
    }
    if(x.move==React){
        if(t.priorTopic.kind==Event && (t.prior==Hot || t.prior==Slipped) && !t.askedBack){
            t.askedBack=true;push(t,t.priorTopic);t.here.event="into_the_water";t.open=Why;
            say(Ask,L"Was that you who went in the water?",L"\ud639\uc2dc \ubb3c\uc5d0 \ub6f0\uc5b4\ub4dc\uc168\ub358 \ubd84 \ub9de\uc544\uc694?","account from earlier talk or kin");return;
        }
        if(x.topic.kind==Small){
            auto line=voice(t,{{L"Fair enough.",L"\uadf8\ub807\uad70\uc694."},{L"Ah.",L"\uc544."},{L"Well, there you are.",L"\ubb50, \uadf8\ub7f0 \uac70\uc8e0."}});
            say(React,line,line,"reply to her explanation");end(t,Answered);return;
        }
        if(h.sad){say(React,L"Thanks for asking.",L"\ubb3c\uc5b4\ubd10 \uc8fc\uc154\uc11c \uace0\ub9c8\uc6cc\uc694.","sympathy");trace(Fine,1);}
        else close(Answered);
        return;
    }
    const bool personal=x.topic.kind==Person || x.topic.kind==Relation || (x.topic==Topic{Plan,0} && h.working && x.aspect==When);
    bool near=h.shared==x.topic || x.move==Follow;
    for(int i=0;i<t.n && !near;++i){
        const Kind k=t.claims[i].topic.kind;
        near=k==Person || (k==Weather && h.working && x.topic.kind==Plan) || k==Relation || k==Matter || k==Plan || (k==Setting && h.seat!=Street);
    }
    if(personal && (!t.ease || !near) && !(x.topic==h.shared)){
        say(Refuse,L"Sorry, do I know you?",L"\uc800\uae30, \uc800\ud76c \uc544\ub294 \uc0ac\uc774\uc608\uc694?","personal, stranger");return;
    }
    if(x.topic.kind==Matter && !t.ease && !h.sad && x.aspect!=HowIs && !(h.shared==x.topic)){
        say(Refuse,L"I'd rather not go into that.",L"\uadf8 \uc598\uae30\ub294 \uc880 \ud558\uace0 \uc2f6\uc9c0 \uc54a\uc544\uc694.","private matter");return;
    }
    if(!t.patience && t.style!=Adores && t.style!=Forgetful){close(Patience);return;}
    const int r=t.repeat;
    if(r>=2){
        const char* step=world::kStyles[t.style].step[(std::min)(3,r-2)];
        l.step=step;
        char k[88];std::snprintf(k,sizeof k,"again %s %s",eq(step,"ask_why")?"ask.why":step,name(t.style));
        const auto* alternative=pick(t,k);
        const auto* known=lastClaim(t,x.topic,x.aspect);
        wchar_t quote[256];
        if(known && !std::wcspbrk(known->words,L"?!") && (!alternative || (h.seed%4==3 && eq(step,"complain"))) &&
            wording(t,k,quote,256,{{"short",known->words}}))alternative=quote;
        if(r==2 && x.topic==Topic{Plan,Clock} && h.dayOfMonth>0 && h.dayOfMonth<=31 && !h.hurry){
            if(h.seed%5==0){
                static const wchar_t* days[]={L"first",L"second",L"third",L"fourth",L"fifth",L"sixth",L"seventh",
                    L"eighth",L"ninth",L"tenth",L"eleventh",L"twelfth",L"thirteenth",L"fourteenth",L"fifteenth",
                    L"sixteenth",L"seventeenth",L"eighteenth",L"nineteenth",L"twentieth",L"twenty-first",
                    L"twenty-second",L"twenty-third",L"twenty-fourth",L"twenty-fifth",L"twenty-sixth",
                    L"twenty-seventh",L"twenty-eighth",L"twenty-ninth",L"thirtieth",L"thirty-first"};
                l.move=Tell;l.because="misheard, day of month";
                if(ko)std::swprintf(l.words,256,L"\uc544, \ub0a0\uc9dc\uc694? %d\uc77c\uc774\uc694.",h.dayOfMonth);
                else std::swprintf(l.words,256,L"Oh, the date? The %ls.",days[h.dayOfMonth-1]);
                return;
            }
            if(h.seed%5==1){
                l.watch=true;say(Tell,h.woman?L"[She turns her watch round.]":L"[He turns his watch round.]",L"[\uc190\ubaa9\uc2dc\uacc4\ub97c \ub3cc\ub824 \ubcf4\uc5ec \uc900\ub2e4.]","shows watch");return;
            }
        }
        if(r==3 && x.topic==Topic{Plan,Clock} && h.dayOfMonth && h.seed%5==0 && known){
            say(Remind,L"Oh, time! ",L"\uc544, \uc2dc\uac04\uc774\uc694! ","corrects date misunderstanding");
            wcscat_s(l.words,known->words);return;
        }
        if(eq(step,"close") || eq(step,"leave") || eq(step,"run_off") || eq(step,"fetch_somebody") || eq(step,"order")){
            const bool firm=!eq(step,"close") && h.courtesy<45;
            say(eq(step,"close")?Close:Leave,firm?L"That's enough.":L"Sorry. I must get on.",firm?L"\uadf8\ub9cc \uc880 \ud558\uc138\uc694.":L"\uc8c4\uc1a1\ud574\uc694. \uac00 \ubd10\uc57c \ud574\uc11c\uc694.","repeat, patience gone");
            if(h.seed%5==0 && h.dayOfMonth && x.topic==Topic{Plan,Clock})put(l.words,ko?L"\uc774\uc820 \uc800\ub3c4 \ud5f7\uac08\ub9ac\ub124\uc694.":L"Now you've got me muddled.");
            else if(alternative && (firm || t.style==Child || t.style==Busy || t.style==Proud || t.style==Plain))put(l.words,alternative);
            else if(h.working)put(l.words,ko?L"\uc800 \uc774\uc81c \uc77c \uc880 \ud560\uac8c\uc694.":L"I'd better get back to work.");
            else if(h.tal<40)put(l.words,ko?L"\uba3c\uc800 \uac08\uac8c\uc694.":L"Must be off.");
            end(t,Patience);return;
        }
        if(eq(step,"notice_repeat") || eq(step,"complain") || eq(step,"refuse")){
            say(eq(step,"complain")?Complain:eq(step,"refuse")?Refuse:Notice,
                t.style==Proud?L"You think I'd lie?":L"You've asked me that.",t.style==Proud?L"\uc81c\uac00 \uac70\uc9d3\ub9d0\uc774\ub77c\ub3c4 \ud574\uc694?":L"\ubc29\uae08 \ubb3c\uc5b4\ubcf4\uc168\uc796\uc544\uc694.","repeat noticed");
            if(alternative)put(l.words,alternative);
            if(x.topic==Topic{Plan,Clock} && h.dayOfMonth && h.seed%5==1)
                put(l.words,ko?L"\ubc29\uae08 \ubcf4\uc5ec \ub4dc\ub838\uc796\uc544\uc694.":L"I've just shown you.");
            return;
        }
        if(eq(step,"ask_why") || eq(step,"ask_understood")){
            t.open=eq(step,"ask_why")?Why:True;
            say(Ask,t.open==Why?L"Why do you want to know?":L"Got that?",t.open==Why?L"\uc65c \uc790\uafb8 \ubb3c\uc5b4\ubcf4\uc138\uc694?":L"\uc774\uc81c \uc544\uc2dc\uaca0\uc5b4\uc694?","repeat, asks back");
            if(alternative)put(l.words,alternative);
            else if(t.open==Why)if(const auto* why=pick(t,"say ask.why her_claim"))put(l.words,why);
            return;
        }
    }
    Claim c;
    const bool cannot=x.topic.kind==Place && x.aspect==Where && r==1 && t.style!=Adores &&
        (h.visiting || h.sad || h.age<13 || (h.working && (h.pat<40 || h.seed%3==0)));
    if(cannot || !lookup(t,c)){
        if(x.topic.kind==Setting && h.seat!=Street && x.topic.id==uint32_t(h.seat)){
            if(const auto* sentence=pick(t,"say remark setting")){
                say(React,sentence,sentence,"waiting together");return;
            }
        }
        say(Unknown,L"I don't know, sorry.",L"\uae00\uc384\uc694, \uc798 \ubaa8\ub974\uaca0\uc5b4\uc694.","no claim");
        // No unsupported witness, whereabouts or directions on a failure to find a claim.
        if(x.topic.kind==Place && (cannot || *h.other)){
            if(*h.other && wording(t,"say send_on.where place",l.words,256,{{"who",h.other}})){
                l.move=SendOn;l.because="another speaker nearby";
            }else if(h.age<13)put(l.words,ko?L"\ub098\ub3c4 \ubab0\ub77c.":L"I don't know the way.");
            else if(h.sad)put(l.words,ko?L"\uc9c0\uae08\uc740 \uc0dd\uac01\uc774 \uc548 \ub098\ub124\uc694.":L"Sorry, my mind's gone blank.");
            else if(h.working)put(l.words,ko?L"\uc9c0\uae08 \uc77c\ud558\ub294 \uc911\uc774\ub77c\uc11c\uc694.":L"Sorry, I'm working.");
            else put(l.words,ko?L"\uc800\ub3c4 \uc774 \ub3d9\ub124\ub294 \ucc98\uc74c\uc774\ub77c\uc11c\uc694.":L"I'm a stranger here myself.");
        }else if(x.topic.kind==Small && h.age>=13 && r==1){
            if(auto* odd=pick(t,"say does_not_know.odd small")){
                put(l.words,odd);l.because="odd question, no claim";
                if(std::wcsstr(odd,ko?L"\uc5b4\uca4c\ub2e4":L"What made")){
                    l.move=AskBack;t.stage=17;t.open=Why;t.askedBack=true;
                }else if(std::wcsstr(odd,ko?L"\ud034\uc988":L"quiz") || std::wcsstr(odd,ko?L"\ub18d\ub2f4":L"joke")){
                    l.move=AskBack;t.stage=18;t.open=True;t.askedBack=true;
                }
            }
        }
        else if(x.topic.kind==Place && h.visiting)say(Unknown,L"I'm a stranger here myself.",L"\uc800\ub3c4 \uc5ec\uae30 \uc0ac\ub78c\uc774 \uc544\ub2c8\ub77c\uc11c\uc694.","visitor");
        else if(h.age<13)say(Unknown,L"Dunno.",L"\ubab0\ub77c.","no claim");
        else if(r==2)say(Unknown,L"I really couldn't say.",L"\uc800\ub3c4 \uc798 \ubaa8\ub974\uaca0\ub294\ub370\uc694.","still unknown");
        else if(r>2)say(Unknown,L"Sorry. No idea.",L"\uc8c4\uc1a1\ud574\uc694. \ubaa8\ub974\uaca0\uc5b4\uc694.","still unknown");
        return;
    }
    bool added=false;
    if(t.style==Adores && t.facts.more){
        Claim extra=c;
        if(t.facts.more(t.facts.user,c,r,extra) && *extra.words && !used(t,extra.words)){c=extra;added=true;}
    }
    if(x.topic.kind==Place && x.topic==h.shared && x.aspect==What && c.source==Self && x.topic.id==Telephone){
        t.open=True;t.askedBack=true;
    }
    l.move=c.source==Guesses?Guess:Tell;
    l.because=name(c.source);
    put(l.words,c.words);
    if(t.n==48){for(int i=1;i<t.n;++i)t.claims[i-1]=t.claims[i];--t.n;}
    l.claim=t.n;t.claims[t.n++]=c;
    // The stored claim stays literal. Only the line on the panel is worded.
    if(r==1 && !added){
        if(x.topic==Topic{Plan,Clock} && x.aspect==When){
            if(t.style==Forgetful && h.seed%2){
                if(const auto* first=pick(t,"say slip.when plan")){
                    std::swprintf(l.words,256,L"%ls %ls",first,c.words);l.move=Slip;l.because="checks watch, corrects himself";
                }
            }else if(h.tal>=40 && h.seed%3==1 && (h.friday || (h.working && h.leaving-int(h.minute)%1440>=120) || test(t,"night"))){
                const auto* note=h.friday?(ko?L"\uace7 \uc8fc\ub9d0\uc774\ub124\uc694.":L"Nearly the weekend."):
                    test(t,"night")?(ko?L"\ub458 \ub2e4 \uc798 \uc2dc\uac04\uc778\ub370\uc694.":L"Past my bedtime."):
                    (ko?L"\ud1f4\uadfc\ud558\ub824\uba74 \uc544\uc9c1 \uba40\uc5c8\ub124\uc694.":L"Hours to go yet.");
                std::swprintf(l.words,256,L"%ls %ls",c.words,note);l.move=Aside;t.extra=true;
            }else if(h.seat==Stop && h.tal>55 && h.seed%3==0){
                std::swprintf(l.words,256,L"%ls %ls",c.words,ko?L"\uadfc\ub370 \ubc84\uc2a4\ub294 \uc548 \uc624\ub124\uc694.":L"And no bus.");
            }else if(!ko && !std::wcsncmp(c.words,L"Nearly ",7) && h.tal>55){
                wchar_t when[32];put(when,c.words);when[0]=L'n';
                std::swprintf(l.words,256,L"It's %ls",when);
            }
            else if(int(h.minute)%5==0 && !h.hurry){
                wchar_t when[32];put(when,c.words);
                if(ko){
                    if(auto* p=std::wcsstr(when,L"\uc774\uc694."))*p=0;
                    if(auto* p=std::wcsstr(when,L"\uc608\uc694."))*p=0;
                }else when[0]+=32;
                wording(t,"say tell.when place",l.words,256,{{"when",when}});
            }
        }else if(x.topic.kind==Place && x.aspect==Where && *c.detail && t.style!=Adores){
            const auto* place=x.topic.id==Telephone?(ko?L"\uacf5\uc911\uc804\ud654":L"the phone box"):(ko?L"\uc6b0\uccb4\ud1b5":L"the postbox");
            wording(t,"say tell.where place",l.words,256,{{"where",c.detail},{"place",place}});
        }else if(x.topic.kind==Event && x.aspect==What && c.source==Saw && h.tal>=60 && std::wcslen(c.words)<80){
            wording(t,"say tell.what event",l.words,256,{{"short",c.words}});
        }else if(x.topic.kind==Event && x.aspect==HowKnown && c.source==Told && *c.detail){
            wording(t,"say tell.how_known event",l.words,256,{{"source",c.detail}});
        }else if(x.topic.kind==Event && x.aspect==ByWhom && c.source==Saw && *c.detail){
            wording(t,"say tell.by_whom event",l.words,256,{{"who",c.detail}});
        }else if(x.topic.kind==Exploit && x.aspect==What && std::wcslen(c.words)<98){
            wording(t,"say tell.what exploit",l.words,256,{{"short",c.words}});
        }else if(x.topic.kind==Matter && x.aspect==What && std::wcslen(c.words)<94 && !h.sad && h.tal>60){
            wording(t,"say tell.what matter",l.words,256,{{"short",c.words}});
        }
    }
    if(r==1 && x.aspect==Where && x.topic.kind==Place && (c.shut || c.soon)){
        const auto* note=c.closedDay && h.sunday?pick(t,"say aside.shut_today place"):nullptr;
        if(!note && c.shut && (c.change<0 || c.opensInDays) && !c.closedDay){
            auto v=pick(t,"say aside.shut_now place");
            if(v && !std::wcschr(v,L'?'))note=v;
        }
        wchar_t timed[112];
        if(!note && c.change>=0 && !c.opensInDays){
            wchar_t when[32];time_words(when,ko,(c.change+2)/5*5);
            if(ko){
                if(auto* p=std::wcsstr(when,L"\uc774\uc694."))*p=0;
                if(auto* p=std::wcsstr(when,L"\uc608\uc694."))*p=0;
            }else when[0]+=32;
            if(wording(t,c.shut?"say aside.shut_now place":"say aside.shuts_soon place",timed,112,
                {{c.shut?"next":"when",when}}))note=timed;
        }
        if(!note)note=c.shut?(ko?L"\uadfc\ub370 \uc9c0\uae08\uc740 \ub2eb\uc558\uc5b4\uc694.":L"It's shut now, though."):(ko?L"\uace7 \ubb38 \ub2eb\uc544\uc694.":L"They're closing soon.");
        if(std::wcslen(l.words)+std::wcslen(note)<254){wcscat_s(l.words,L" ");wcscat_s(l.words,note);}
        l.move=Aside;l.because=c.closedDay?"closed today":c.shut?"board, shut now":"board, closing soon";
        t.extra=true;
        auto& saved=t.claims[l.claim];
        if(c.change>=0 && note!=timed){
            saved.next=When;
            put(saved.ask,c.shut?(ko?L"\uba87 \uc2dc\uc5d0 \uc5f4\uc5b4\uc694?":L"When do they open?"):(ko?L"\uba87 \uc2dc\uc5d0 \ub2eb\uc544\uc694?":L"When do they shut?"));
        }
    }else if(r==1 && x.aspect==Where && x.topic.kind==Place && c.destination>=0 && !t.extra && t.style!=Adores){
        const bool guide=h.canLead && !h.hurry && !h.working && c.metres>12 &&
                         (t.style==Helps || (h.nextPlace==c.destination && h.tal>=40));
        if(guide){
            t.extra=true;t.open=True;t.stage=11;t.askedBack=true;
            l.move=AskBack;l.because=t.style==Helps?"offers to show the way":"same way";
            auto same=h.nextPlace==c.destination?pick(t,"say aside.same_way place"):nullptr;
            wcscat_s(l.words,L" ");
            wcscat_s(l.words,same?same:ko?L"\uc81c\uac00 \uc55e\uc7a5\uc124\uae4c\uc694?":L"Shall I show you?");
        }else if(t.style==Forgetful && h.seed%2){
            wchar_t slip[192];
            if(wording(t,"say slip.where place",slip,192,{{"place",c.words}})){
                put(l.words,slip);l.move=Slip;l.because="hesitates, recalls place";t.extra=true;
            }
        }else if(h.tal>=40 && h.seed%3==1){
            const wchar_t* aside=nullptr;
            if(h.previous==c.destination)aside=ko?L"\uc800\ub3c4 \ubc29\uae08 \uac70\uae30\uc11c \uc654\uc5b4\uc694.":L"I've just come from there.";
            else if(h.rain && c.metres>100)aside=ko?L"\uac00\ub2e4 \ub2e4 \uc816\uc73c\uc2dc\uaca0\ub294\ub370\uc694.":L"You'll get soaked on the way.";
            else if(c.metres>480)aside=ko?L"\uac78\uc5b4\uac00\ub824\uba74 \uc2dc\uac04\uc774 \uc880 \uac78\ub824\uc694.":L"Allow a bit of time.";
            else if(c.metres>180)aside=ko?L"\uc870\uae08 \uac78\uc73c\uc154\uc57c \ub3fc\uc694.":L"It's a bit of a walk.";
            if(aside){wcscat_s(l.words,L" ");wcscat_s(l.words,aside);l.move=Aside;t.extra=true;l.because="route or previous stop";}
        }
    }else if(!t.extra && !t.askedBack && r==1 && x.aspect==What && x.topic.kind==Place && c.source==Knows &&
             h.tal>=40 && h.seed%3==2 && t.style!=Adores && h.age>=18 && !h.hurry){
        const wchar_t* back=ko?L"\uc774 \ub3d9\ub124\ub294 \ucc98\uc74c\uc774\uc138\uc694?":L"First time round here?";
        t.stage=10;
        if(h.wet){t.stage=12;back=ko?L"\ub2e4 \uc816\uc73c\uc168\ub124\uc694. \uad1c\ucc2e\uc73c\uc138\uc694?":L"You're soaked. Are you all right?";}
        else if(h.halfKnown){t.stage=13;back=ko?L"\uc5b4\ub514\uc11c \ubd4c \uc801 \uc788\ub098\uc694?":L"Do I know you from somewhere?";}
        else if(x.topic.id==Doctor){t.stage=14;back=ko?L"\uc5b4\ub514 \uc544\ud504\uc138\uc694?":L"Not feeling well?";}
        else if(test(t,"night")){t.stage=15;back=ko?L"\ud63c\uc790 \uac00\uc2dc\uac8c\uc694?":L"Going on your own?";}
        const auto* prompt=pick(t,t.stage==10?"say ask_back.from_here place":t.stage==12?"say ask_back.wet person":
            t.stage==13?"say ask_back.face person":t.stage==15?"say ask_back.alone person":"say ask_back.why place");
        if(prompt && std::wcschr(prompt,L'?') && (t.stage==13 || t.stage==15 ||
           (t.stage==10 && !std::wcsstr(prompt,L"come from") && !std::wcsstr(prompt,L"\uc624\uc168\uc5b4"))))back=prompt;
        wcscat_s(l.words,L" ");wcscat_s(l.words,back);
        l.move=AskBack;l.because="answers, asks back";t.extra=true;t.askedBack=true;t.open=True;
    }else if(t.style==Adores && !added && r==1 && x.aspect==Where && x.topic.kind==Place)std::swprintf(l.words,256,L"%ls %ls",c.words,ko?L"\uc81c\uac00 \uac19\uc774 \uac00 \ub4dc\ub9b4\uae4c\uc694?":L"Shall I show you?");
    if(x.topic.kind==Person && x.aspect==Who)t.ease=(std::max)(2,t.ease);
    if(c.topic.kind==Matter && x.aspect==HowIs && r==1)trace(Fine,1);
    if((r>1 && !added) || used(t,l.words)){
        const bool adores=t.style==Adores;
        if(eq(l.step,"remind"))l.move=Remind;
        const wchar_t* lead=ko?L"\ub124, ":L"Yes. ";
        if(adores){
            static const wchar_t* en[]={L"Of course. ",L"Yes, yes. ",L"No trouble. ",L"Ask again if you like. ",L"Oh, happily. ",L"Go on, I've got time. "};
            static const wchar_t* kr[]={L"\uadf8\ub7fc\uc694. ",L"\ub124, \ub124. ",L"\uad1c\ucc2e\uc544\uc694. ",L"\ub610 \ubb3c\uc5b4\ubcf4\uc154\ub3c4 \ub3fc\uc694. ",L"\uc544, \uadf8\ub7fc\uc694. ",L"\uc800 \uc2dc\uac04 \ub9ce\uc544\uc694. "};
            lead=(ko?kr:en)[(r-1)%6];
        }else if(t.style==Patient && r==2)lead=ko?L"\ub124, \ucc9c\ucc9c\ud788 \ub9d0\uc500\ub4dc\ub9b4\uac8c\uc694. ":L"Of course. ";
        else if(t.style==Helps)lead=ko?(r==2?L"\ucc9c\ucc9c\ud788\uc694. ":L"\uc790, \ubcf4\uc138\uc694. "):(r==2?L"Listen. ":L"Look, here. ");
        else if(t.style==Forgetful)lead=ko?(r==2?L"\uc544, \ub9de\ub2e4. ":L"\ucc38, "):(r==2?L"Oh, yes. ":L"Now then. ");
        else if(t.style==Child)lead=ko?(r==2?L"\ub610? ":L"\ud55c \ubc88 \ub354! "):(r==2?L"Again? ":L"One more go! ");
        else if(l.move==Remind && x.topic==Topic{Plan,Clock} && h.war>55)lead=ko?L"\ub124, \uc9c0\uae08 ":L"It's ";
        else if(l.move==Remind && x.topic==Topic{Plan,Clock} && h.working)lead=ko?L"\uc544\uc9c1 ":L"Still ";
        else if(l.move==Remind)lead=ko?L"\uc544\uae4c \ub9d0\uc500\ub4dc\ub9b0 \ub300\ub85c, ":L"As I said, ";
        wchar_t short_[192];put(short_,c.words);
        if(l.move==Remind){
            if(auto* p=std::wcspbrk(short_,L".!?");p && p[1]==L' ')p[1]=0;
            if(short_[0]>=L'A' && short_[0]<=L'Z' && short_[0]!=L'I')short_[0]+=32;
        }
        std::swprintf(l.words,256,L"%ls%ls",lead,short_);
        if(!added && *l.step && std::wcslen(short_)<100){
            char key[72];std::snprintf(key,sizeof key,"again %s %s",l.step,name(t.style));
            wording(t,key,l.words,256,{{"short",short_}});
        }
    }
    if(!t.askedBack && !h.sad && h.tal>60 && h.seat==Pub && x.topic.kind==Setting && c.next==NoAspect && t.interest>45){
        t.open=True;t.askedBack=true;
        std::swprintf(l.words,256,L"%ls %ls",c.words,ko?L"\uc790\uc8fc \uc624\uc138\uc694?":L"Do you come here often?");
    }
}
}
const Line& reply(Talk& t){
    if(t.herTurn || t.ended!=Going)return t.line;
    ++t.turns;
    t.line={};
    speak(t);
    auto& l=t.line;
    const bool ko=t.here.ko;
    if(!answers(t.last.move,l.move)){
        // No free-standing observation in place of the reply.
        l.claim=-1;l.move=Close;l.because="no admissible continuation";
        put(l.words,ko?L"\uc8c4\uc1a1\ud558\uc9c0\ub9cc \uc774\uc81c \uac00 \ubd10\uc57c \ud574\uc694.":L"Sorry. I'd better go.");
        end(t,NothingOpen);
    }
    if(!ko){
        bool start=true;
        for(auto& ch:l.words){
            if(!ch)break;
            if(start && ch>=L'a' && ch<=L'z')ch-=32;
            if(ch!=L' ')start=std::wcschr(L".!?",ch)!=nullptr;
        }
    }
    if(used(t,l.words)){
        if((t.style==Adores || t.style==Forgetful) && l.claim>=0){
            const auto& c=t.claims[l.claim];
            const wchar_t* en[]={L"Oh, yes.",L"Of course.",L"Right.",L"No trouble.",L"Yes.",L"Certainly.",L"Sure.",L"Mm."};
            const wchar_t* kr[]={L"\uc544, \ub124.",L"\uadf8\ub7fc\uc694.",L"\ub9de\uc544\uc694.",L"\uad1c\ucc2e\uc544\uc694.",L"\ub124.",L"\ubb3c\ub860\uc774\uc8e0.",L"\uc88b\uc544\uc694.",L"\uc74c."};
            const auto* w=ko?kr:en;
            for(int i=0;i<64 && used(t,l.words);++i)std::swprintf(l.words,256,L"%ls %ls %ls",w[i%8],c.words,w[i/8]);
        }else{
            l.move=Close;l.because="nothing left";l.claim=-1;
            put(l.words,ko?L"\uadf8\ub7fc \uc804 \uc774\ub9cc\uc694.":L"I'll leave you to it.");
            end(t,NothingOpen);
        }
    }
    if(t.usedN==64){for(int i=1;i<t.usedN;++i)t.used[i-1]=t.used[i];--t.usedN;}
    t.used[t.usedN++]=hash(l.words);
    if(t.style!=Adores)t.patience=(std::max)(0,t.patience-(t.repeat>1?9:3));
    t.interest=std::clamp(t.interest+(l.claim>=0 && t.repeat==1?5:-4),0,100);
    if(l.claim>=0 || t.said!=Unsaid)t.ease=(std::max)(1,t.ease);
    keep(t,l.move,t.hand[0],t.open!=NoAspect?t.open:t.last.aspect,false);
    t.herTurn=true;
    if(t.turns>=47 && t.style!=Adores && t.style!=Forgetful)end(t,NothingOpen);
    return l;
}
void digest(const Talk& t,Archive& a){
    if(t.here.citizen==~0u)return;
    auto& recent=a.previous[a.cursor++%6];
    recent.who=t.here.citizen;recent.count=(std::min)(7,t.usedN);
    for(int j=0;j<recent.count;++j)recent.lines[j]=t.used[j];
    for(uint32_t key:t.phrasing)if(key)recent.lines[recent.count++]=key;
    Digest d{};
    for(int i=0;i<a.n;++i)if(a.kept[i].citizen==t.here.citizen){
        d=a.kept[i];
        for(int j=i+1;j<a.n;++j)a.kept[j-1]=a.kept[j];
        --a.n;break;
    }
    if(a.n==200){for(int i=1;i<200;++i)a.kept[i-1]=a.kept[i];--a.n;}
    d.citizen=t.here.citizen;d.minute=uint32_t(t.here.minute);
    if(t.hand[0].kind!=None || !d.flags){
        d.kind=t.hand[0].kind;d.topic=t.hand[0].id;d.aspect=t.last.aspect;
    }
    d.ended=t.ended;d.ease=uint8_t(t.ease);
    d.flags=uint8_t(d.kind==Matter || d.kind==Relation || (d.kind==Event && d.topic) || (d.kind==Place && t.line.move!=Unknown && t.line.move!=SendOn && t.ease));
    if(t.said!=Unsaid && (t.said==Hot || t.said==Slipped || (d.claim!=Hot && d.claim!=Slipped))){d.claim=t.said;d.subject=t.about.kind;d.about=t.about.id;}
    d.n=uint8_t((std::min)(t.count,5));
    for(int i=0;i<d.n;++i){
        const Count& r=t.asked[i];
        d.asked[i]={r.topic.id,r.topic.kind,r.aspect,r.times,uint8_t((std::min)(255u,d.minute-r.minute))};
    }
    a.kept[a.n++]=d;
}
void save(const Archive& a,std::vector<uint8_t>& out){
    const uint32_t tail[]={0x314b4c54u,uint32_t(a.n)};
    auto bytes=[&](const void* p,size_t n){auto b=static_cast<const uint8_t*>(p);out.insert(out.end(),b,b+n);};
    bytes(a.kept,a.n*sizeof(Digest));bytes(tail,sizeof tail);
}
size_t load(Archive& a,const uint8_t* p,size_t n){
    a={};waiting()={};
    uint32_t tail[2];
    if(n<sizeof tail)return n;
    std::memcpy(tail,p+n-sizeof tail,sizeof tail);
    if(tail[0]!=0x314b4c54u || tail[1]>200 || tail[1]*sizeof(Digest)>n-sizeof tail)return n;
    size_t start=n-sizeof tail-tail[1]*sizeof(Digest);
    for(uint32_t i=0;i<tail[1];++i){
        Digest d;
        std::memcpy(&d,p+start+i*sizeof d,sizeof d);
        if(d.n>5 || d.kind>None || d.subject>None || d.claim>Help || d.ease>3 || d.ended>Refused)continue;
        bool ok=true;
        for(int k=0;k<d.n;++k)if(d.asked[k].kind>None || d.asked[k].aspect>NoAspect)ok=false;
        if(ok)a.kept[a.n++]=d;
    }
    return start;
}
} }
