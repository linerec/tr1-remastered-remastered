// A second input to the same room. No scene file, no supplied claims.
// Pick a public place in his folded day. The last minute before the
// next journey is a hurry. A person still at work can give a short answer.
struct Outing {
    uint32_t citizen;
    int day,place,minute,first,last;
    bool due,working;
    int previous=-1,next=-1,came=-1,off=-1;
};
bool outing(uint32_t c,int day,Outing& o){
    namespace in=minds::in;
    const auto& d=in::digest(c,day);
    if(!d.n)return false;
    const int start=toss(d.n);
    for(int j=0;j<d.n;++j){
        const int i=(start+j)%d.n;
        const auto& l=d.seg[i];
        if(l.place>=net.places.n || l.place>=book.places() || l.at==in::AtHome || l.at==in::OnWay ||
           l.at==in::Asleep || l.at==in::InSchool || net.places[l.place].kind==traffic::Home)continue;
        const int first=int(std::ceil(l.from*60)),last=int((std::min)(24.f,i+1<d.n?d.seg[i+1].from:24.f)*60)-1;
        if(last<first || first<240)continue;
        const bool due=i+1<d.n && d.seg[i+1].from<24 && d.seg[i+1].at==in::OnWay && !toss(3);
        const int m=due?last:first+toss(last-first+1);
        o={c,day,l.place,m,first,last,due,l.at==in::AtWork};
        if(o.working){
            const auto end=[&](int z){return int((std::min)(24.f,z+1<d.n?d.seg[z+1].from:24.f)*60);};
            o.came=first;o.off=last+1;
            for(int z=i-1;z>=0;--z)if(d.seg[z].at==in::AtWork && o.came-end(z)<=150)o.came=int(d.seg[z].from*60);
            for(int z=i+1;z<d.n;++z)if(d.seg[z].at==in::AtWork && int(d.seg[z].from*60)-o.off<=150)o.off=end(z);
        }
        for(int z=i+1;z<d.n;++z)if(d.seg[z].at!=in::OnWay){o.next=d.seg[z].place;break;}
        if(m-first<15)for(int z=i-1;z>=0;--z)if(d.seg[z].at!=in::OnWay){o.previous=d.seg[z].place;break;}
        return true;
    }
    return false;
}
struct Local {
    Here h;
    int phone=-1;
    Need need=Telephone;
    float dx=0,dz=0;
    string diary;
    year::Air air{};
    static bool tag(void* p,const char* word){
        auto& f=*static_cast<Local*>(p);
        auto who=f.h.citizen;
        if(auto trait=book.temper(who)){
            const char* keys[]={"agg","cou","war","tal","hum","neat","pat","tru","pri","wor"};
            for(int i=0;i<10;++i){
                auto size=std::strlen(keys[i]);
                if(!std::strncmp(word,keys[i],size))
                    return word[size]=='+'?trait[i]>=60:word[size]=='-' && trait[i]<=40;
            }
        }
        char key[48];std::snprintf(key,sizeof key,"title=%s",word);
        return world::has(book.ways(who),key) || world::has(book.ways(who),word);
    }
    static bool get(void* p,Topic topic_,Aspect a,Claim& c){
        const auto& f=*static_cast<Local*>(p);
        c.topic=topic_;c.aspect=a;
        if(topic_==Topic{Place,f.need} && f.phone>=0 && !f.h.visiting){
            c.destination=f.phone;
            for(const auto& b:boards)if(b.place==f.phone)board(c,b.hours,citizens::day_of_year(int(f.h.minute/1440)),int(f.h.minute)%1440);
            return direction(f.h,topic_,a,f.dx,f.dz,book.place(f.phone,f.h.ko).c_str(),c);
        }
        if(topic_.kind==Weather){
            return sky(f.h,f.air,c);
        }
        if(topic_.kind==Setting && f.h.seat!=Street && a==What){
            c.source=Self;
            const int m=int(f.h.minute)%1440-f.h.arrived;
            const bool ko=f.h.ko;
            if(f.h.seat==Stop){
                if(m<4){
                    if(m==0)wcscpy_s(c.words,ko?L"\ubc29\uae08 \uc654\uc5b4\uc694.":L"Just got here.");
                    else if(m==1)wcscpy_s(c.words,ko?L"\uc774\uc81c 1\ubd84\ucbe4\uc694.":L"A minute, if that.");
                    else wcscpy_s(c.words,ko?L"\ud55c \uc774\uc0bc \ubd84\uc774\uc694.":L"Two or three minutes.");
                }
                else if(ko)swprintf_s(c.words,L"\ud55c %d\ubd84 \ub410\uc5b4\uc694.",m);
                else swprintf_s(c.words,L"About %d minutes.",m);
                return true;
            }
            return false;
        }
        if(topic_==Topic{Plan,0} && a==When && f.h.leaving>=0){
            wchar_t s[32];time_words(s,f.h.ko,f.h.leaving);wcscpy_s(c.words,s);c.source=Self;return true;
        }
        if(topic_==Topic{Plan,Clock} && a==When){
            const int m=int(f.h.minute)%1440;
            c.source=Self;
            wchar_t clock[32];time_words(clock,f.h.ko,m);
            wcscpy_s(c.words,clock);return true;
        }
        return false;
    }
    void arrive(Outing o,bool ko){
        const auto& point=net.places[o.place];
        air=year::air(citizens::day_of_year(o.day),o.minute/60.f);
        h={};h.ko=ko;h.citizen=o.citizen;h.minute=o.day*1440.+o.minute;
        h.seed=h.citizen*2654435761u+uint32_t(h.minute/60);h.age=book.age(h.citizen);
        h.courtesy=book.courtesy(h.citizen);h.rain=air.rain>.1f;
        if(const auto* tr=book.temper(h.citizen)){
            h.war=tr[2];h.tal=tr[3];h.pat=tr[6];h.pri=tr[8];h.odd=tr[9]>55;
        }
        book.prepare(h.citizen);
        const auto state=minds::state(h.citizen,h.minute);
        const auto bond=minds::bond(h.citizen);
        h.liking=bond.liking;h.admiration=bond.admiration;
        h.woman=book.woman(h.citizen);h.shopkeeper=world::has(book.ways(h.citizen),"title=shopkeeper");
        h.came=o.came;h.off=o.off;h.arrived=o.first;h.leaving=o.last==1439?-1:o.last+1;
        h.lonely=state.need[minds::Company]>=62;h.drunk=state.mood==minds::Tipsy;
        h.cross=state.seems==minds::Cross;
        h.previous=o.previous;h.nextPlace=o.next;
        h.foreign=world::has(book.ways(h.citizen),"foreign");
        h.suspicious=world::has(book.ways(h.citizen),"title=guard") || world::has(book.ways(h.citizen),"title=constable");
        h.visiting=world::has(book.ways(h.citizen),"visitor");
        h.hurry=o.due;h.working=o.working && !o.due;
        h.sad=state.seems==minds::Low && state.sign>=minds::kPlain;
        if(point.kind==traffic::Bench)h.seat=Bench;
        if(point.kind==traffic::Pub)h.seat=Pub;
        if(point.kind==traffic::Cafe || point.kind==traffic::Shop)h.seat=Counter;
        if(point.kind==traffic::BusStop)h.seat=Stop;
        calendar(h,citizens::day_of_year(o.day));
        phone=directory.nearest(net,need,point.x,point.z,o.minute);
        if(phone>=0){dx=net.places[phone].x-point.x;dz=net.places[phone].z-point.z;}
        char label[192];
        std::snprintf(label,sizeof label,"k%05u age %d, day %d %02d.%02d, %s, %s, ",h.citizen,h.age,o.day,o.minute/60,o.minute%60,
            air.snow>.1f?"snow":h.rain?"rain":air.fog>.3f?"fog":"dry",h.hurry?"leaving in a minute":h.working?"at work":"stopped");
        diary=label+utf(book.place(o.place,false));
    }
};
std::vector<Record> strangers_of(const Outing (&days)[2],int kind,bool ko,int odd,Archive& archive){
    std::vector<Record> result;
    Local f;Talk t;
    const auto who=string("k")+to_string(days[0].citizen);
    auto print=[&](bool her,const wchar_t* text,string why){result.push_back({her?"L":who,utf(text),why});};
    auto answer=[&](){
        const auto& l=t.line;
        string why=string(name(t.style))+" -> "+name(l.move)+", "+l.because;
        if(t.repeat)why+=", asked "+to_string(t.repeat);
        if(l.claim>=0 && t.last.topic.kind==Place && t.claims[l.claim].source==Knows){
            why+=", town place "+to_string(f.phone);
            const auto& c=t.claims[l.claim];
            if(c.metres)why+=", "+to_string(c.metres)+"m direct";
            if(c.change>=0)why+=", board "+to_string(c.change)+"min, day +"+to_string(c.opensInDays);
        }
        if(l.claim>=0 && (t.last.topic.kind==Setting || t.last.topic==Topic{Plan,0}))
            why+=", diary minutes "+to_string(f.h.arrived)+" to "+to_string(f.h.leaving)+(f.h.came<0?"":", working day "+to_string(f.h.came)+" to "+to_string(f.h.off));
        if(t.last.topic.kind==Small)why+=", talk "+to_string(f.h.tal)+(f.h.lonely?", lonely":"");
        if(t.ended)why+=", end "+string(ending(t.ended));
        print(false,l.words,why);
    };
    auto take=[&](const MoveOn& x){
        print(true,x.words,string(x.because)+" -> "+name(x.move)+" "+topic(x.topic,x.aspect));
        hear(t,x);reply(t);answer();
    };
    auto type=[&](const wchar_t* en,const wchar_t* kr){take(understand(t,ko?kr:en));};
    for(int j=0;j<(kind==4?2:1);++j){
        const Need wants[]={Tea,Station,PostOffice,PostBox,Chemist};
        f.need=kind==0?wants[odd]:kind==4?(odd==4?Telephone:wants[odd]):Telephone;
        f.arrive(days[j],ko);
        auto& h=f.h;
        h.canLead=!h.working && !h.hurry && h.nextPlace==f.phone;
        open(t,h,{&f,Local::get,nullptr,Local::tag},archive);
        print(true,ko?L"\uc800\uae30\uc694.":L"Excuse me.",f.diary+(days[j].due?", second E":", attention"));
        answer();
        if(!t.ended){
            if(kind>=5){
                if(kind==5 && odd==4)type(L"Have you been here long?",L"\uc5ec\uae30 \uc624\ub798 \uacc4\uc168\uc5b4\uc694?");
                else if(kind==5)type(L"Been on long?",L"\uc77c\ud55c \uc9c0 \uc624\ub798\ub418\uc168\uc5b4\uc694?");
                else if(kind==6)type(L"Have you been here long?",L"\uc5ec\uae30 \uc624\ub798 \uacc4\uc168\uc5b4\uc694?");
                else type(L"Has the weather cleared up at all?",L"\ubc16\uc5d0 \ub0a0\uc528 \uc880 \uac30\uc5b4\uc694?");
                MoveOn q[4];
                if(!t.ended && rows(t,q) && q[0].move==Follow)take(q[0]);
            }else if(kind==3){
                type(L"...",L"...");
                if(!t.ended)type(L"...",L"...");
            }else if(kind==2){
                const wchar_t* en[]={L"Do pigeons get lost?",L"Does the sea ever get tired?",L"Can a clock be lonely?",L"Do fish dream?",L"Is Tuesday always blue?"};
                const wchar_t* kr[]={L"\ube44\ub458\uae30\ub3c4 \uae38\uc744 \uc783\uc5b4\uc694?",L"\ubc14\ub2e4\ub3c4 \uc9c0\uce60 \ub54c\uac00 \uc788\uc744\uae4c\uc694?",L"\uc2dc\uacc4\ub3c4 \uc678\ub85c\uc6b8\uae4c\uc694?",L"\ubb3c\uace0\uae30\ub3c4 \uafc8\uafc0\uae4c\uc694?",L"\ud654\uc694\uc77c\uc740 \ub298 \ud30c\ub780\uc0c9\uc774\uc5d0\uc694?"};
                const auto k=odd;type(en[k],kr[k]);
            }else if(j){
                MoveOn q[4];
                if(t.open==True && rows(t,q))take(q[0]);
                else if(t.here.shared.kind==Place && rows(t,q))take(q[0]);
                else if(!std::strcmp(t.line.because,"memory faded")){
                    type(L"I asked you the way the other day.",L"\uba70\uce60 \uc804\uc5d0 \uc81c\uac00 \uae38\uc744 \ubb3c\uc5b4\ubd24\uc5b4\uc694.");
                }else type(L"Have you got the time?",L"\uc9c0\uae08 \uba87 \uc2dc\uc608\uc694?");
            }else{
                if(kind==1)type(L"Have you got the time?",L"\uc9c0\uae08 \uba87 \uc2dc\uc608\uc694?");
                else if(f.need==PostOffice)type(L"Could you tell me where the post office is?",L"\uc6b0\uccb4\uad6d\uc774 \uc5b4\ub514\uc778\uc9c0 \uc544\uc138\uc694?");
                else if(f.need==Chemist)type(L"Is there a chemist near here?",L"\uadfc\ucc98\uc5d0 \uc57d\uad6d \uc788\uc5b4\uc694?");
                else if(f.need==Tea)type(L"Anywhere I can get a cup of tea?",L"\uadfc\ucc98\uc5d0 \ucc28 \ub9c8\uc2e4 \ub370 \uc788\uc5b4\uc694?");
                else if(f.need==PostBox)type(L"Is there a postbox nearby?",L"\uc6b0\uccb4\ud1b5\uc774 \uc5b4\ub514\uc608\uc694?");
                else if(f.need==Station)type(L"Which way to the station?",L"\uc5ed\uc774 \uc5b4\ub290 \ucabd\uc774\uc5d0\uc694?");
                else type(L"Is there a telephone near here?",L"\uadfc\ucc98\uc5d0 \uacf5\uc911\uc804\ud654 \uc788\uc5b4\uc694?");
                for(int k=1;k<(kind==1?4:kind==0?2:1) && !t.ended;++k){
                    MoveOn q[4];int n=rows(t,q),i=0;
                    for(;i<n;++i)if(kind==1?(q[i].topic==t.last.topic && q[i].move==Ask):q[i].move==Follow)break;
                    if(kind==1 && k==2 && h.seed%5==0)type(L"No, what time is it?",L"\uc544\ub1e8, \uc9c0\uae08 \uba87 \uc2dc\uc608\uc694?");
                    else if(i<n)take(q[i]);
                    else if(kind==1)type(L"What time is it?",L"\uc9c0\uae08 \uba87 \uc2dc\uc608\uc694?");
                    else type(L"Thanks anyway.",L"\uadf8\ub798\ub3c4 \uace0\ub9c8\uc6cc\uc694.");
                }
            }
            if(!t.ended && (t.open==True || t.open==Why)){
                MoveOn q[4];if(rows(t,q))take(q[0]);
            }
            if(!t.ended && kind==2)end(t,SheLeaves);
            if(!t.ended && kind!=3){
                if(kind==5 || kind==7)type(kind==5?L"Thanks. I'll let you get on.":L"Thank you.",kind==5?L"\uace0\ub9c8\uc6cc\uc694. \uc77c \ubcf4\uc138\uc694.":L"\uace0\ub9c8\uc6cc\uc694.");
                else if(t.line.claim<0 || kind==6)type(L"Goodbye.",L"\uc548\ub155\ud788 \uacc4\uc138\uc694.");
                else type(L"Thank you.",L"\uace0\ub9c8\uc6cc\uc694.");
            }
        }
        if(!t.ended)end(t,SheLeaves);
        digest(t,archive);
    }
    return result;
}
void strangers(int count,bool mixed){
    rng=mixed?26031997:19970831;
    Archive history[2];
    if(count<1 || count>book.citizens())throw std::runtime_error("bad sample size");
    std::cout<<"Seed "<<rng<<" / adult diary outings, real town and sky. Stratified by activity, clock response and memory. Due = final minute.\n";
    if(!mixed)std::cout<<"First ten by errand, shift, rain and wait. Repeats off duty (five clock groups, including proud and patient). Odd questions at a stop in the day. Silence includes departures. Returns to locals originally off duty, one faded memory.\n";
    int early=0,ordinal=0,busy=0;
    std::vector<bool> seen(book.citizens());
    for(int i=0;i<count && ordinal++<count*2000;){
        auto c=uint32_t(toss(book.citizens()));
        if(seen[c] || book.age(c)<18)continue;
        int first=toss(270),k=i%30;
        int kind=k<10?0:k<15?1:k<20?2:k<25?3:4;
        if(k>=5 && k<10)kind=k==5 || k==9?5:k==6?7:6;
        if(mixed)kind=k<5?0:k<10?5:k<15?6:k<19?7:k<22?1:k<25?2:k<27?3:4;
        Outing days[2]{};
        if(!outing(c,first,days[0]) || (kind==4 && !outing(c,first+2,days[1])))continue;
        auto& o=days[0];
        const auto at=net.places[o.place].kind;
        const auto seed=c*2654435761u+uint32_t(first*24+o.minute/60);
        if(kind==5 && (!o.working || o.last>=1439))continue;
        if(kind==6 && (o.working || o.last>=1439 || (at!=traffic::BusStop && at!=traffic::Bench && at!=traffic::Pub)))continue;
        if(kind==7 && ((at!=traffic::Shop && at!=traffic::Cafe && at!=traffic::Pub) || o.working || o.last>=1439 || year::air(citizens::day_of_year(first),o.minute/60.f).rain<=.1f))continue;
        if(!mixed){
            if(k==2 && o.minute<1150)continue; // ask about the post office after tea
            if(kind==1){
                if(seed%5!=unsigned(k-10) || o.working)continue;
                auto traits=book.temper(c);
                if(k==13 && (!traits || traits[8]<=75))continue;
                if(k==14 && (!traits || traits[6]<=70 || traits[8]>75 || traits[2]>70))continue;
            }
            if(kind==4 && (o.working || days[1].due || world::has(book.ways(c),"visitor")))continue;
            if(kind==4 && ((c*2654435761u+uint32_t((first+2)*24+days[1].minute/60))%4==0)!=(k==27))continue;
            if(k==7 && at!=traffic::Pub)continue;
            if(k==8 && at==traffic::Pub)continue;
        }
        if(o.due && kind!=3)continue;
        if(o.working || o.due)++busy;
        seen[c]=true;++i;
        const char* const titles[]={"follow","repeat","odd","silence","two days later","at work","waiting or sitting","weather"};
        std::cout<<"\n== "<<i<<" "<<titles[kind]<<" / "<<utf(book.name(c,false))<<" || "<<utf(book.name(c,true))<<"\n";
        auto en=strangers_of(days,kind,false,(i-1)%5,history[0]),ko=strangers_of(days,kind,true,(i-1)%5,history[1]);
        check(en.size()==ko.size(),"parallel turns");
        for(size_t a=0;a<(std::min)(en.size(),ko.size());++a){
            check(en[a].who==ko[a].who && en[a].reason==ko[a].reason,"parallel meaning "+en[a].reason+" / "+ko[a].reason);
            std::cout<<en[a].who<<" | "<<en[a].line<<" || "<<ko[a].line<<"\n    because "<<en[a].reason<<"\n";
            if(a==1 && en[a].reason.find("end ")!=string::npos)++early;
        }
    }
    check(int(std::count(seen.begin(),seen.end(),true))==count,"incomplete diary sample");
    std::cout<<"\nEarly departures at first meeting: "<<early<<" / "<<count<<", working or due "<<busy<<"\n";
}
