// Offline. talkroom tools/talkroom.txt [town directory] or talkroom --proof [town directory].
// Street roles are inputs here. The focus worker tests the casting and movement.
#define NOMINMAX
#include <windows.h>
#include "city_ground.h"
#include "city_world.h"
#include "city_data.h"
#include "city_mind.h"
#include "city_citizens.h"
#include "city_walkers.h"
#include "year_air.h"
#include "city_mind_in.h"
#include "city_traffic.h"
#include "city_ground_places.h"
#include "city_rooms_data.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace trmod;
using namespace trmod::ground;
namespace {
using std::string;
using std::wstring;
using std::to_string;
citizens::Citizens book;
city::File file;
traffic::Net net;
Directory directory;
struct Board {int place;float hours[28];};
std::vector<Board> boards;
void load_boards(const wstring& path){
    rooms::File roomsFile;string why;
    if(!roomsFile.load(path.c_str(),why))throw std::runtime_error(why);
    size_t nr,np,nh;
    auto house=file.get<rooms::House>("ROOM",nr);
    auto plan=roomsFile.get<rooms::Plan>("PLAN",np);
    auto hours=roomsFile.get<float>("HOUR",nh);
    for(size_t i=0;i<np && (i+1)*28<=nh;++i)for(size_t j=0;j<nr;++j)
        if(!std::strncmp(plan[i].name,house[j].name,16) && house[j].place>=0){
            Board b{};b.place=house[j].place;
            std::copy_n(hours+i*28,28,b.hours);boards.push_back(b);break;
        }
}
int bad=0;
void check(bool ok,const string& msg){
    if(!ok && ++bad<=16)std::cerr<<"FAIL "<<msg<<'\n';
}
wstring wide(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    wstring r(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);
    return r;
}
string utf(const wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string r(n,0);
    if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);
    return r;
}
string strip(const string& s){
    auto a=s.find_first_not_of(" \t\r");
    return a==string::npos?"":s.substr(a,s.find_last_not_of(" \t\r")-a+1);
}
wstring words(string s,bool ko){
    const auto i=s.find("||");
    return wide(strip(i==string::npos?s:ko?s.substr(i+2):s.substr(0,i)));
}
template<class T> T parse(const string& s,T last){
    for(int i=0;i<=int(last);++i)if(s==name(T(i)))return T(i);
    throw std::runtime_error("unknown name "+s);
}
string topic(Topic q,Aspect a){
    // A fallback key hashes the original spelling. Its number is local to a language.
    if(q.kind==Small)return string("small (typed).")+name(a);
    return string(name(q.kind))+" "+to_string(q.id)+"."+name(a);
}
struct Detail {Claim claim;int turn;};
struct Room {
    Here h;
    Talk t;
    Want want;
    int trust=0;
    minds::State state{};
    bool snapshot=false;
    uint32_t kin=~0u;
    std::vector<Detail> details;
    string event,purpose,who,where,tags;
    Facts facts(){return {this,get,trace,tag,related,more};}
    static bool related(void* p,uint32_t id){return static_cast<Room*>(p)->kin==id;}
    static bool tag(void* p,const char* key){return world::has(static_cast<Room*>(p)->tags.c_str(),key);}
    static void trace(void* p,Value,int delta){static_cast<Room*>(p)->trust+=delta;}
    static bool more(void* p,const Claim& c,int turn,Claim& out){
        for(const auto& d:static_cast<Room*>(p)->details)
            if(d.turn==turn && d.claim.topic==c.topic && d.claim.aspect==c.aspect){out=d.claim;return true;}
        return false;
    }
    static bool get(void* p,Topic q,Aspect a,Claim& out){
        auto& r=*static_cast<Room*>(p);
        for(auto& d:r.details)if(!d.turn && d.claim.topic==q && d.claim.aspect==a){out=d.claim;return true;}
        const auto& h=r.h;
        out.topic=q;out.aspect=a;out.source=Self;
        const uint32_t c=h.citizen;
        if(q==Topic{Place,Telephone} && a==Where){
            out.source=Knows;
            wcscpy_s(out.words,h.ko?L"\uc6b0\uccb4\uad6d \uc606\uc774\uc694. \uc800\uae30\uc694.":L"By the post office. Just there.");return true;
        }
        if(q==Topic{Plan,Clock} && a==When){
            wchar_t now[32];time_words(now,h.ko,int(h.minute)%1440);wcscpy_s(out.words,now);return true;
        }
        if(c>=uint32_t(book.citizens()))return false;
        wstring s;
        if(q.kind==Person)s=book.say(c,a==Who?citizens::Name:a==Where?citizens::Past:citizens::Work,h.ko);
        if(q.kind==Matter)s=a==Next?book.say(c,citizens::Decide,h.ko):minds::why_words(c,r.snapshot?r.state:minds::state(c,h.minute),h.ko);
        if(q.kind==Plan && q.id==0){
            walkers::Line lines[24];
            int n=book.day(c,book.plan(int(h.minute/1440)),lines,24);
            for(int i=0;i<n;++i)if(lines[i].from>int(h.minute)%1440/60.f){
                s=book.place(lines[i].place,h.ko);break;
            }
        }
        if(s.empty() || s.size()>=192)return false;
        wcscpy_s(out.words,s.c_str());return true;
    }
    void fact(std::istringstream& in,bool extra){
        Detail d{};auto& c=d.claim;
        string k,a,src,n,b,s;
        if(extra)in>>d.turn;
        in>>k>>c.topic.id>>a>>src>>n>>c.leads.id>>b;
        c.topic.kind=parse(k,None);c.aspect=parse(a,NoAspect);c.source=parse(src,Broadcast);
        c.leads.kind=parse(n,None);c.next=parse(b,NoAspect);
        std::getline(in,s);
        auto j=s.find(" / ");
        wcscpy_s(c.words,words(s.substr(0,j),h.ko).c_str());
        if(j!=string::npos)wcscpy_s(c.ask,words(s.substr(j+3),h.ko).c_str());
        details.push_back(d);
    }
};
struct Record {string who,line,reason;};
const char* ending(End e){
    static const char* all[]={"open","answered","nothing open","bus","patience","she walks on","refused"};return all[e];
}
std::vector<Record> run(const char* path,bool ko){
    std::ifstream input(path);
    if(!input)throw std::runtime_error("cannot read scene file");
    std::vector<Record> out;
    Archive archive;
    Room r;
    auto& h=r.h;auto& t=r.t;
    bool on=false,walking=false;
    int delay=100,number=0;
    auto print=[&](string speaker,const wstring& line,string reason){
        out.push_back({speaker,utf(line),reason});
    };
    auto answer=[&](){
        const auto& l=t.line;
        string why=string(l.because)+" -> "+name(l.move)+" ("+name(t.style);
        if(t.repeat)why+=", asked "+to_string(t.repeat);
        if(*l.step)why+=", "+string(l.step);
        if(r.trust)why+=", trust "+to_string(r.trust);
        if(t.ended)why+=", end "+string(ending(t.ended));
        print(r.who,l.words,why+")");
    };
    auto finish=[&](){
        if(!on)return;
        if(!t.ended)end(t,SheLeaves);
        digest(t,archive);on=false;
    };
    for(string line;std::getline(input,line);){
        ++number;
        line=strip(line);
        if(line.empty() || line[0]=='#')continue;
        std::istringstream in(line);
        string cmd,s;
        in>>cmd;
        if(cmd=="=="){
            finish();r=Room{};h.ko=ko;h.seed=0;walking=false;delay=100;
            out.push_back({"",line,""});continue;
        }
        if(cmd=="tag"){std::getline(in,r.tags);r.tags=strip(r.tags);}
        else if(cmd=="who"){
            in>>r.who>>h.citizen>>h.age;
            while(in>>s){
                if(s=="walk")walking=true;
                else if(s=="hurry")h.hurry=true;
                else if(s=="odd")h.odd=true;
                else if(s=="adores")h.admiration=90;
                else if(s=="sad")h.sad=true;
                else if(s=="met")h.met=true;
                else if(s=="wet")h.wet=true;
                else if(s=="car")h.onCar=true;
                else r.tags+=s+" ";
            }
        }else if(cmd=="where"){
            in>>r.where;h.seat=r.where=="stop"?Stop:r.where=="bench"?Bench:r.where=="pub"?Pub:r.where=="queue"?Queue:
                r.where=="train"?Train:r.where=="lift"?Lift:r.where=="counter"?Counter:r.where=="shelter"?Shelter:Street;
        }else if(cmd=="hour"){int day,hour,m;in>>day>>hour>>m;h.minute=day*1440+hour*60+m;}
        else if(cmd=="weather"){in>>s;h.rain=s=="rain";}
        else if(cmd=="seed")in>>h.seed;
        else if(cmd=="kin")in>>r.kin;
        else if(cmd=="event"){
            in>>r.event;
            if(!world::event(r.event.c_str()))throw std::runtime_error(line);
            uint32_t id=0;
            if(in>>id)h.shared={Event,id};
        }else if(cmd=="purpose")in>>r.purpose;
        else if(cmd=="wait"){int n=0;in>>n;delay+=n;h.minute+=n/60.;}
        else if(cmd=="fact" || cmd=="more")r.fact(in,cmd=="more");
        else if(cmd=="action"){
            std::getline(in,s);print(" ",words(s,ko),r.where+" "+r.event);
        }else if(cmd=="voice"){
            string actor;in>>actor;std::getline(in,s);s=strip(s);
            Talk speaker;speaker.here=h;speaker.facts=r.facts();
            const auto age=actor.find(':');
            if(age!=string::npos){
                speaker.here.age=std::stoi(actor.substr(age+1));actor.resize(age);
            }
            auto p=pick(speaker,s.c_str());
            check(p!=nullptr,s);
            print(actor,p?p:L"?",r.event+" -> "+s);
        }else if(cmd=="drive"){
            auto& w=r.want;
            w.age=h.age;w.fan=w.recognises=w.company=true;
            in>>w.courage>>w.admiration>>w.exposure>>w.fame;
            w.nudged=delay>=120;
            auto d=weigh(w,"autograph");
            check(w.nudged?d.dare:d.hesitate,"shy fan");
            string cause=string("fan, ")+(w.nudged?"encouraged, ":"")+"drive "+to_string(d.drive)+", cost "+to_string(d.cost);
            print(" ",d.dare?(ko?L"[\ub2e4\uac00\uc628\ub2e4]":L"[Comes over.]"):(ko?L"[\uba38\ubb47\uac70\ub9b0\ub2e4]":L"[Hangs back.]"),cause);
            if(d.dare)r.purpose="autograph";
            delay=0;
        }else if(cmd=="speak"){
            finish();
            h.event=r.event.c_str();h.purpose=r.purpose.c_str();
            open(t,h,r.facts(),archive);
            auto cause=r.where+" "+to_string(int(h.minute)%1440/60)+"h"+(h.rain?" rain":"");
            if(passing(t.here,walking,delay<=6,false)){
                print("L",ko?L"\uc548\ub155\ud558\uc138\uc694.":L"Morning.",cause+" -> greeting only");
                print(r.who,ko?L"\ub124, \uc548\ub155\ud558\uc138\uc694.":L"Morning.","courtesy, walks on, no panel");delay=0;continue;
            }
            if(r.purpose.empty())print("L",ko?L"\uc800\uae30\uc694.":L"Excuse me.",cause+(delay<=6?", second E":", stopped"));
            on=true;answer();if(t.ended)finish();
        }else if(cmd=="row" || cmd=="say"){
            if(!on){check(false,"no talk at "+to_string(number));continue;}
            MoveOn x;
            if(cmd=="say"){std::getline(in,s);x=understand(t,words(s,ko).c_str());}
            else{
                MoveOn q[4];int n=rows(t,q),i=0;in>>i;
                if(i<1 || i>n){check(false,"missing row at "+to_string(number));continue;}
                x=q[i-1];
            }
            print("L",x.words,string(x.because)+" -> "+name(x.move)+" "+topic(x.topic,x.aspect));
            hear(t,x);reply(t);
            check(answers(x.move,t.line.move),line+" -> "+name(t.line.move));
            answer();if(t.ended)finish();
        }else if(cmd=="leave")finish();
        else throw std::runtime_error("bad command "+line);
    }
    finish();return out;
}
struct Budget {
    using Clock_=std::chrono::steady_clock;
    Clock_::time_point start;
    int n=0;double total=0,peak=0;
    void begin(){start=Clock_::now();}
    void stop(){
        double ms=std::chrono::duration<double,std::milli>(Clock_::now()-start).count();
        total+=ms;peak=(std::max)(peak,ms);++n;
    }
    void report(const char* label){
        std::cout<<label<<" n="<<n<<" mean_ms="<<total/n<<" max_ms="<<peak<<'\n';
        check(total/n<=.05 && peak<=.3,label);
    }
};
uint32_t rng=1997;
int toss(int n){
    rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
    return int(rng%uint32_t(n));
}
void profiles(Here& h,int style){
    switch(style){
    case Busy:h.hurry=true;h.working=true;break;
    case Patient:h.pat=82;break;
    case Adores:h.age=28;h.admiration=75;break;
    case Forgetful:h.age=81;h.odd=true;break;
    case Helps:h.war=87;h.pat=55;break;
    case Child:h.age=10;break;
    case Suspicious:h.suspicious=true;break;
    case Proud:h.pri=91;break;
    }
}
void ladders(){
    Room r;
    auto& t=r.t;
    Archive a;
    for(int i=Plain;i<=Proud;++i){
        r.h=Here{};r.h.citizen=uint32_t(i);r.h.minute=650;profiles(r.h,i);
        open(t,r.h,r.facts(),a);check(t.style==i,"style");
        std::cout<<name(t.style);
        for(int j=1;j<=8 && !t.ended;++j){
            hear(t,understand(t,j%2?L"Is there a phone?":L"Where's the telephone?"));
            auto& l=reply(t);
            std::cout<<" "<<j<<"/"<<name(l.move)<<"."<<l.step;
            check(t.repeat==j && answers(Ask,l.move),"ladder count or adjacency");
            if(j>1)check(!std::strcmp(l.step,world::kStyles[i].step[(std::min)(j-2,3)]),"skipped repeat step");
            if(i==Adores || i==Forgetful)check(!t.ended && l.claim>=0,"should go on");
        }
        std::cout<<" -> "<<ending(t.ended)<<'\n';
        if(i!=Adores && i!=Forgetful)check(t.ended==Patience,"failed to leave");
        if(!t.ended)end(t,SheLeaves);
        digest(t,a);
        if(i==Plain){
            r.h.minute+=2;open(t,r.h,r.facts(),a);
            check(t.ended==Patience,"reopen too soon");
        }
    }
    Archive restored;
    std::vector<uint8_t> data(47,71);
    check(load(restored,data.data(),data.size())==47 && !restored.n,"pre-talk save");
    save(a,data);
    check(load(restored,data.data(),data.size())==47 && restored.n==a.n &&
        !std::memcmp(a.kept,restored.kept,sizeof(Digest)*a.n),"round trip");
    r.h={};r.h.citizen=200;r.h.minute=1000;
    open(t,r.h,r.facts(),restored);
    hear(t,understand(t,L"Phone?"));reply(t);
    hear(t,understand(t,L"Are you sure?"));reply(t);
    check(t.repeat==1 && t.last.aspect==True,"different aspect");
    digest(t,restored);r.h.minute+=6;
    open(t,r.h,r.facts(),restored);hear(t,understand(t,L"Where is a telephone?"));reply(t);
    check(t.repeat==2,"ten minute carry");
    r.h.minute+=5;open(t,r.h,r.facts(),restored);hear(t,understand(t,L"Phone?"));reply(t);
    check(t.repeat==1,"expiry");
    std::cout<<"digest="<<sizeof(Digest)<<" bytes per speaker, old tail and round trip checked\n";
}
void street_checks(){
    check(!suitable(Tea,"a tobacconist") && !suitable(Tea,"an estate agent") &&
          !suitable(PostOffice,"the postbox") && !suitable(Station,"the railway"),"wrong destination");
    for(auto need:{Tea,Station,PostBox,PostOffice,Telephone,Chemist})
        check(!directory.sites[need].empty(),"missing service");
    for(int at:directory.sites[PostOffice])for(int box:directory.sites[PostBox])check(at!=box,"post office is postbox");
    for(int m=0;m<1440;++m)for(bool ko:{false,true}){
        wchar_t clock[32]{};time_words(clock,ko,m);
        check(*clock && clock[std::wcslen(clock)-1]==L'.' && !std::wcspbrk(clock,L"0123456789"),"spoken time");
    }
    float hours[28]{};
    for(int i=1;i<7;++i){hours[i*4]=9;hours[i*4+1]=17;}
    int sunday=2;
    while(almanac::date(sunday).weekday!=6)++sunday;
    Claim shut,soon;
    board(shut,hours,sunday,600);board(soon,hours,sunday+2,1000);
    check(shut.shut && shut.closedDay && shut.opensInDays && shut.change==540,"Sunday and next opening");
    check(!soon.shut && soon.soon && soon.change==1020,"closing soon");
    Room r;Archive a;
    auto& h=r.h;auto& t=r.t;
    h.citizen=10;h.minute=598;h.visiting=true;
    wcscpy_s(h.other,L"the woman by the bench");
    open(t,h,r.facts(),a);hear(t,understand(t,L"Phone?"));reply(t);
    check(t.line.move==SendOn && std::wcsstr(t.line.words,h.other) && t.line.claim<0,"send on");
    h={};h.citizen=11;h.minute=620;h.nextPlace=100;h.canLead=true;
    profiles(h,Helps);
    Detail d{};d.claim.topic={Place,Telephone};d.claim.aspect=Where;
    d.claim.destination=100;d.claim.metres=60;wcscpy_s(d.claim.words,L"Across the road.");
    r.details.push_back(d);
    open(t,h,r.facts(),a);hear(t,understand(t,L"Phone?"));reply(t);
    MoveOn q[4];check(t.line.move==AskBack && rows(t,q)>0,"offer escort");
    if(rows(t,q)){hear(t,q[0]);reply(t);check(t.lead==100 && t.ended==Answered,"accept escort");}
    h={};h.citizen=12;h.minute=630;h.seed=1;profiles(h,Forgetful);
    open(t,h,r.facts(),a);hear(t,understand(t,L"Phone?"));reply(t);
    check(t.line.move==Slip && t.line.claim>=0,"slip and repair");
    std::cout<<"Services, 2880 time wordings, Sunday, closing soon, referral, escort and slip checked\n";
}
void random_talks(){
    Room r; Archive a;
    auto& t=r.t;
    Budget prepare,pages,setup,turn;
    int offered=0,typed=0,claims=0;
    for(int i=0;i<10000;++i){
        auto& h=r.h;h={};
        h.citizen=uint32_t(toss(book.citizens()));h.minute=1440*20+500+toss(600);
        h.ko=toss(2)!=0;h.tal=toss(100);h.seed=rng;h.seat=Seat(toss(9));h.courtesy=toss(101);
        h.wet=!toss(6);h.hurt=!toss(15);h.sad=!toss(12);h.met=!toss(3);
        profiles(h,toss(9));
        switch(toss(14)){
        case 0:h.event="into_the_water";h.purpose="are_you_ok";h.shared={Event,12};break;
        case 1:if(h.age>=18)h.purpose="autograph";break;
        case 2:h.purpose="thank";break;
        case 3:h.purpose="that_is_mine";h.event="stands_on_it";break;
        case 4:h.visible={Event,23};break;
        default:break;
        }
        // The game already has the state of nearby people in their glance.
        pages.begin();book.prepare(h.citizen);pages.stop();
        prepare.begin();r.state=minds::state(h.citizen,h.minute);r.snapshot=true;prepare.stop();
        setup.begin();open(t,h,r.facts(),a);setup.stop();
        std::vector<wstring> said{t.line.words};
        int lasts=2+toss(14);
        for(int j=0;!t.ended && j<=lasts;++j){
            MoveOn q[4];int n=rows(t,q);
            check(n>=0 && n<=4,"row count");
            offered+=n;
            for(int k=0;k<n;++k){
                const auto& x=q[k];
                check(x.because && *x.because && *x.words,"empty row or cause");
                if(x.topic.kind==Setting)check(h.seat!=Street,"no seat");
                if(x.move==Follow)check(t.line.claim>=0,"follow without claim");
                if(x.move==Offer)check(t.ease && x.topic.kind==Matter,"help without need");
                if(x.topic.kind==Person && x.move==Ask)check(t.ease>0,"personal too early");
                for(int l=0;l<k;++l)check(std::wcscmp(x.words,q[l].words)!=0,"row twice");
            }
            MoveOn x;
            if(j==lasts || !n)x=understand(t,L"Goodbye.");
            else if(!toss(3)){
                static const wchar_t* type[]={L"Why?",L"Phone?",L"Where's the telephone?",L"Where are you off to?",
                    L"Your name?",L"Thanks.",L"Really?",L"Who told you?",L"...",L"Are you all right?",L"Sorry."};
                x=understand(t,type[toss(11)]);++typed;
            }else x=q[toss(n)];
            turn.begin();hear(t,x);const auto& l=reply(t);MoveOn next[4];rows(t,next);turn.stop();
            if(!answers(x.move,l.move))check(false,string(name(x.move))+" -> "+name(l.move));
            check(*l.words && *l.because,"no answer reason");
            check(std::find(said.begin(),said.end(),l.words)==said.end(),"same citizen line twice");
            said.emplace_back(l.words);
            claims+=l.claim>=0;
            check(t.patience>=0 && t.patience<=100 && t.interest>=0 && t.interest<=100,"bounds");
        }
        check(t.ended!=Going,"open after goodbye");
        digest(t,a);
    }
    std::cout<<"10000 seeded talks, "<<offered<<" rows, "<<typed<<" typed, "<<claims<<" claims, "<<a.n<<" saved. Final input if still open: goodbye.\n";
    std::cout<<"Facing citizen, decompress book page if cold, mean_ms="<<pages.total/pages.n<<" max_ms="<<pages.peak<<'\n';
    std::cout<<"Offline state snapshot, mean_ms="<<prepare.total/prepare.n<<" max_ms="<<prepare.peak<<'\n';
    setup.report("open incl. archive");turn.report("hear + reply + next rows incl. fixture lookup");
}
#include "talkroom_strangers.inl"
void walks(){
    Budget step;
    for(int fame:{0,5}){
        Measure m;
        int count=0,fans=0,dare=0,high=0;
        for(int sec=0;sec<86400;sec+=2){
            const auto c=uint32_t(toss(book.citizens()));
            Want w;
            w.fame=fame;w.age=book.age(c);w.courtesy=book.courtesy(c);w.exposure=fame?100:0;
            w.fan=book.fan(c,citizens::FigLara);w.recognises=fame!=0;
            if(auto tr=book.temper(c)){w.courage=tr[1];w.talk=tr[3];}
            w.admiration=book.regard(c,citizens::FigLara,100,w.exposure/100.f).g[citizens::GAdmiration];
            if(w.fan)++fans;
            w.company=toss(5)==0;
            step.begin();const auto d=weigh(w,"autograph");const bool speak=d.dare && m.permits(sec,!fame);step.stop();
            if(d.dare)++dare;
            if(!speak)continue;
            check(w.fan && w.courage>=55 && d.drive>d.cost,"unjustified approach");
            m.spoken(sec,!fame);++count;
            int n=0;for(double when:m.times)if(sec-when<(fame?900:600))++n;
            high=(std::max)(high,n);
        }
        std::cout<<"Step "<<fame<<" / 24 simulated hours, one passer per 2s, "<<fans<<" fan sightings, "<<dare<<" willing, "<<count<<" spoke, peak "<<high<<" in "<<(fame?15:10)<<" min\n";
        check(high<=(fame?4:1),"walk cap");
    }
    for(int plain=0;plain<=1;++plain){
        Measure m;std::vector<int> times;
        for(int sec=0;sec<3600;++sec)if(m.permits(sec,plain!=0)){
            const int cap=plain?1:4;
            if(int(times.size())>=cap)check(sec-times[times.size()-cap]>=(plain?600:900),"sliding cap");
            times.push_back(sec);m.spoken(sec,plain!=0);
        }
        check(!times.empty(),"empty stress");
    }
    Want w;w.admiration=100;w.exposure=100;w.courage=90;w.fame=5;w.recognises=true;
    check(!weigh(w,"autograph").dare,"not a fan");w.fan=true;
    check(weigh(w,"autograph").dare,"courage");
    w.armed=true;check(!weigh(w,"autograph").dare,"gun");w.armed=false;
    w.unsafe=true;check(!weigh(w,"autograph").dare,"after shot");
    step.report("approach cost + rolling cap");
}
}
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"talkroom SCENES|--proof|--strangers N|--days N [TOWN]\n";return 2;}
    try{
        const bool mixed=!std::strcmp(argv[1],"--days");
        const bool sample=mixed || !std::strcmp(argv[1],"--strangers");
        if(argc>=3 || sample){
            wstring dir=sample?(argc>=4?wide(argv[3]):L"../data_lead"):wide(argv[2]);string why;
            if(!book.load((dir+L"\\citizens.dat").c_str()) || !file.load((dir+L"\\city.trc").c_str(),why) ||
               !net.bind(file,why))throw std::runtime_error("town unavailable "+why);
            directory.start(book,net,file);
            if(sample)load_boards(dir+L"/rooms.trr");
            minds::World w;w.book=w.told=&book;w.net=&net;
            if(!minds::open(dir.c_str(),w))throw std::runtime_error("minds unavailable");
            std::cout<<"Town loaded: "<<book.citizens()<<" citizens\n";
        }
        if(sample)strangers(argc>=3?std::atoi(argv[2]):30,mixed);
        else if(!std::strcmp(argv[1],"--proof")){
            if(!minds::ready())throw std::runtime_error("supply town for proofs");
            ladders();street_checks();random_talks();walks();
            std::cout<<"Failures: "<<bad<<'\n';
        }else{
            auto en=run(argv[1],false),ko=run(argv[1],true);
            std::cout<<"Offline. Scene facts and street roles supplied. Panel moves resolved by city_ground.\n";
            check(en.size()==ko.size(),"language alignment");
            for(size_t i=0;i<(std::min)(en.size(),ko.size());++i){
                const auto& a=en[i];
                if(a.who.empty()){std::cout<<"\n"<<a.line<<'\n';continue;}
                check(a.who==ko[i].who && a.reason==ko[i].reason,"language mismatch "+a.line);
                std::cout<<a.who<<" | "<<a.line<<" || "<<ko[i].line<<"\n    because "<<a.reason<<"\n";
            }
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";++bad;}
    if(minds::ready())minds::close();
    return bad?1:0;
}
