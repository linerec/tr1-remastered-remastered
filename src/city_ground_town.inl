// Inside city_life.cpp. Take one snapshot per encounter. No scanning the street on panel ticks.
namespace {
struct Witness {
    Chat who;
    ground::Here here;
    minds::State state{};
    minds::Memory seen[18]{};
    int n=0,place=0,deep=0;
    walkers::Line line;
    bool there=false,planned=false,kindness=false;
    const wchar_t* typed=L"";
    float tx=0,tz=0;
} witness;
bool kin_of(void* context,uint32_t other){
    auto& w=*static_cast<Witness*>(context);
    const auto c=w.who.citizen;
    const int day=citizens::day_of_year(w.who.days);
    return other<uint32_t(t.book.citizens()) && (t.book.has(c,other,citizens::RMarriedTo,day) ||
        t.book.has(c,other,citizens::RHasForBestFriend,day) || t.book.has(c,other,citizens::RSiblingOf,day));
}
bool holds_here(void* context,const char* word){
    auto& w=*static_cast<Witness*>(context);
    const auto c=w.who.citizen;
    const auto is=[&](const char* k){return !std::strcmp(word,k);};
    if(is("man") || is("woman"))return t.book.woman(c)==is("woman");
    if(is("company") || is("alone"))return (w.who.partner!=~0u)==is("company");
    if(is("cold"))return year::now().warm<7;
    if(is("driver"))return world::has(t.book.ways(c),"title=bus_driver");
    if(is("cross"))return w.state.seems==minds::Cross;
    if(is("to_work"))return w.planned && !w.there && w.line.purpose==walkers::ToWork;
    if(is("half_knows"))return !w.here.known && fame::knows(c,w.here.minute).name;
    if(is("friend"))return w.here.liking>40;
    static const char* traits[]={"agg","cou","war","tal","hum","neat","pat","tru","pri","wor"};
    if(const auto* tr=t.book.temper(c))for(int i=0;i<10;++i){
        auto len=std::strlen(traits[i]);
        if(!std::strncmp(word,traits[i],len))return word[len]=='+'?tr[i]>=60:word[len]=='-' && tr[i]<=40;
    }
    char title[64];
    std::snprintf(title,sizeof title,"title=%s",word);
    return world::has(t.book.ways(c),word) || world::has(t.book.ways(c),title);
}
void record_talk(void* context,ground::Value value,int trust){
    auto& w=*static_cast<Witness*>(context);
    if(!minds::ready())return;
    if(value==ground::Fine && trust>0){
        if(w.kindness)return;
        w.kindness=true;
    }
    minds::Talk delta{};
    delta.trust=int8_t(trust);
    delta.kind=value==ground::Fine && trust>0?minds::Kindness:minds::Talked;
    if(value==ground::Help || (value==ground::Fine && trust>0))delta.liking=1;
    minds::talked(w.who.citizen,minds::clock(),delta);
}
bool claim_for(void* context,ground::Topic topic,ground::Aspect a,ground::Claim& out){
    namespace g=ground;
    auto& w=*static_cast<Witness*>(context);
    const uint32_t c=w.who.citizen;
    const bool ko=w.here.ko;
    const auto& b=t.book;
    const int day=citizens::day_of_year(w.who.days);
    const auto say=[&](const std::wstring& line,g::Aspect next=g::NoAspect){
        if(line.empty())return false;
        size_t n=(std::min)(line.size(),size_t(191));
        if(line.size()>n){const auto cut=line.find_last_of(L".!?",n-1);if(cut==std::wstring::npos)return false;n=cut+1;}
        std::copy_n(line.c_str(),n,out.words);out.words[n]=0;out.next=next;
        return true;
    };
    const auto clock_=[&](int m){
        wchar_t s[32];g::time_words(s,ko,m);
        return say(s,out.next);
    };
    if(topic.kind==g::Weather)return g::sky(w.here,year::now(),out);
    if(topic.kind==g::Small){
        bool plain=false;
        if(citizens::topic(w.typed)==citizens::NoTopic && !*small::matched(w.typed,ko,plain))return false;
        const auto line=life_answer(w.who,w.typed,ko,w.deep,false);
        return say(line);
    }
    if(topic.kind==g::Event){
        for(int i=0;i<w.n;++i){
            const auto& m=w.seen[i];
            minds::Deed d{};
            if(m.deed!=topic.id || !minds::deed_of(m.deed,d))continue;
            out.source=m.source==minds::Saw?g::Saw:m.source==minds::HeardIt?g::Heard:m.source==minds::ToldBy?g::Herself:
                m.source==minds::InThePaper?g::Paper:m.source==minds::OnTheSet?g::Broadcast:g::Told;
            out.sure=uint8_t(m.hops?55:m.depth==minds::InDetail?95:80);out.twist=m.twist;out.from=m.from;
            if(a==g::HowKnown && m.from && m.from!=~0u && m.hops){
                const auto src=minds::as_citizen(m.from);
                if(src>=uint32_t(b.citizens()))return false;
                const auto who=called(c,src,ko);
                if(who.size()<80)wcscpy_s(out.detail,who.c_str());
                return say(ko?who+L"\ud55c\ud14c \ub4e4\uc5c8\uc5b4\uc694.":who+L" told me.");
            }
            if(a==g::What){
                if(d.to==minds::as_who(c) && d.who==minds::kLara){
                    uint32_t which=0;
                    auto mine=minds::to_her(c,w.here.minute,ko,&which);
                    if(which==m.deed && !mine.empty())return say(mine,g::When);
                }
                g::Aspect next=g::NoAspect;
                if(m.hops && m.from && minds::as_citizen(m.from)<uint32_t(b.citizens()))next=g::HowKnown;
                else if(!m.hops && !m.twist && m.depth!=minds::Hazy){
                    next=g::When;
                    if(out.source==g::Saw && d.who!=minds::kNobody){
                        const auto actor=minds::as_citizen(d.who);
                        if(d.who==minds::kLara || actor==c)next=g::ByWhom;
                        else if(actor<uint32_t(b.citizens())){
                            int count=0;
                            const auto* links=b.between(c,actor,count);
                            for(int j=0;j<count;++j)if(b.holds(links[j],day) && !b.struck(c,links[j]) &&
                                citizens::fact(links[j]).knows==citizens::KnownAll)next=g::ByWhom;
                        }
                    }
                }
                return say(minds::deed_words(m.deed,m.twist,ko,false),next);
            }
            if(m.twist || m.hops || m.depth==minds::Hazy)return false;
            if((a==g::ByWhom || a==g::Who) && out.source==g::Saw && d.who!=minds::kLara && d.who!=minds::kNobody){
                const uint32_t actor=minds::as_citizen(d.who);
                int count=0;
                if(actor>=uint32_t(b.citizens()))return false;
                if(actor==c)return say(ko?L"\uc811\ub2c8\ub2e4.":L"Me.",g::When);
                const auto* links=b.between(c,actor,count);
                for(int j=0;j<count;++j)
                    if(b.holds(links[j],day) && !b.struck(c,links[j]) && citizens::fact(links[j]).knows==citizens::KnownAll)
                    {
                        const auto who=called(c,actor,ko);
                        if(who.size()<80)wcscpy_s(out.detail,who.c_str());
                        return say(who,g::When);
                    }
                return false;
            }
            if(a==g::When)return clock_(int(d.minute)%1440);
            if((a==g::ByWhom || a==g::Who) && out.source==g::Saw && d.who==minds::kLara)
                return say(ko?L"\uc9c0\uae08 \uc81c \uc55e\uc5d0 \uacc4\uc2dc\uc796\uc544\uc694.":L"Well, you.",g::When);
            if(a==g::Where && out.source==g::Saw){
                float least=12*434.f;int best=-1;
                for(int j=0;j<int(t.places.size());++j){
                    const auto& p=t.places[j];const float distance=std::hypot(p.x-d.x,p.z-d.z);
                    if(distance<least){least=distance;best=j;}
                }
                return best>=0 && say(b.place(best,ko),g::When);
            }
        }
        return false;
    }
    out.source=g::Self;
    if(topic.kind==g::Matter){
        const bool matter=minds::why_kind(w.state.why)==minds::WhyMatter;
        if(!matter && a==g::HowIs)return say(minds::why_words(c,w.state,ko));
        if(a==g::Next){
            if(b.stage(c,w.who.days,ko))return false;
            const auto choice=b.say(c,citizens::Decide,ko);
            return choice!=b.say(c,citizens::Closed,ko) && say(choice);
        }
        if(a==g::Why && !matter)return say(minds::why_words(c,w.state,ko));
        if(a==g::What || a==g::HowIs || a==g::Why){
            if(!matter && !(w.here.shared==topic) && topic.id!=c)return false;
            citizens::Matter issues[8];
            const int k=b.matters(c,issues,8);
            const int which=int(minds::why_what(w.state.why)&255);
            if(matter && which>0 && which<k)return say(minds::why_words(c,w.state,ko));
            const bool open=!b.stage(c,w.who.days,ko);
            if(k>0 && issues[0].other<uint32_t(b.citizens()) && w.here.trust>20){
                const auto other=issues[0].other;
                int count=0;
                const auto* links=b.between(c,other,count);
                for(int j=0;j<count;++j){
                    const auto f=citizens::fact(links[j]);
                    if(f.knows!=citizens::KnownAll || !b.holds(links[j],day) || b.struck(c,links[j]))continue;
                    out.leads={g::Relation,other};
                    wcscpy_s(out.ask,ko?L"\ub204\uad6c \uc598\uae30\uc608\uc694?":L"Who's that, then?");
                    auto issue=b.issue(c,w.who.days,ko);
                    const auto person=b.name(other,ko);
                    if(!person.empty() && person.size()<80 && issue.find(person)!=std::wstring::npos)
                        wcscpy_s(out.detail,person.c_str());
                    return say(issue,g::Who);
                }
            }
            return say(b.issue(c,w.who.days,ko),open?g::Next:g::NoAspect);
        }
    }
    if(topic.kind==g::Relation){
        int n=0;
        const auto* f=b.facts(c,n);
        uint64_t added[16];
        const int extra=b.later(c,added,16);
        for(int j=-extra;j<n;++j){
            auto raw=j<0?added[j+extra]:f[j];const auto r=citizens::fact(raw);
            if(r.rel>=citizens::RCount || !b.holds(raw,day) || b.struck(c,raw) || r.knows!=citizens::KnownAll ||
                r.to>=uint32_t(b.citizens()) || (topic.id!=c && r.to!=topic.id))continue;
            const auto& rel=citizens::relation(r.rel);
            if(a==g::Since)return r.since && say(std::to_wstring(r.since)+(ko?L"\ub144\ubd80\ud130\uc694.":L"."));
            if(a==g::Who || a==g::What){
                const auto word=b.woman(r.to)?(ko?rel.her_ko:rel.her):(ko?rel.his_ko:rel.him);
                auto line=b.name(r.to,ko)+L", "+word+(ko?L"[\uc774\uc5d0\uc694].":L".");
                if(ko)small::particles(line);
                out.from=r.to;
                if(topic.id!=c && !b.stage(c,w.who.days,ko)){
                    out.leads={g::Matter,c};
                    return say(line,g::Next);
                }
                if(r.since)wcscpy_s(out.ask,ko?L"\uc5b8\uc81c\ubd80\ud130\uc694?":L"Since when?");
                return say(line,r.since?g::Since:g::NoAspect);
            }
        }
    }
    if(topic.kind==g::Exploit){
        auto k=fame::knows(c,w.here.minute);
        if(!k.name || !(k.chapters&fame::finished()))return false;
        out.source=k.way==fame::ByPaper?g::Paper:k.way==fame::BySet?g::Broadcast:g::Told;
        out.sure=65;
        return a==g::What && say(fame::line(c,w.here.minute,fame::AboutIt,ko),g::True);
    }
    if(topic.kind==g::Person){
        if(a==g::Who)return say(b.say(c,citizens::Name,ko));
        if(a==g::Where)return say(b.say(c,citizens::Past,ko));
        if(a==g::What)return say(b.say(c,citizens::Work,ko));
    }
    if(topic.kind==g::Setting){
        if(w.here.seat==g::Bench && a==g::What)return say(ko?L"\ub124, \uc549\uc73c\uc138\uc694.":L"No, go ahead.");
        if(w.here.seat==g::Shelter && a==g::What)return say(ko?L"\uc880 \ub354 \uc62c \uac83 \uac19\uc740\ub370\uc694.":L"Looks set in to me.");
        minds::Glance glance{};
        const int slot=minds::slot_of(c);
        if(slot>=0 && minds::glance(slot,glance) && glance.waits>0){
            out.leads={g::Plan,0};
            wcscpy_s(out.ask,ko?L"\uc5b4\ub514 \uac00\uc138\uc694?":L"Where are you off to?");
            return say(glance.waits>50?(ko?L"\uc880 \ub410\uc5b4\uc694.":L"A fair while."):(ko?L"\uc774\uc81c \ub9c9 \uc654\uc5b4\uc694.":L"Only just got here."),g::Where);
        }
    }
    if(topic.kind==g::Plan){
        if(topic.id==g::Clock)return a==g::When && clock_(w.who.minute);
        walkers::Line lines[24];
        int n=b.day(c,b.plan(w.who.days),lines,24);
        float hour=w.who.minute/60.f;
        for(int j=0;j<n;++j)if(lines[j].from>(hour<4?hour+24:hour) && lines[j].purpose!=walkers::ToHome){
            if(a==g::When){
                if(minds::why_kind(w.state.why)==minds::WhyMatter && w.here.trust>20){
                    out.leads={g::Matter,c};out.next=g::What;
                    wcscpy_s(out.ask,ko?L"\ubb34\uc2a8 \uc77c \uc788\uc73c\uc138\uc694?":L"Is something wrong?");
                }
                return clock_(int(lines[j].from*60)%1440);
            }
            if(a==g::Where || a==g::Next){
                wcscpy_s(out.ask,ko?L"\uc5b8\uc81c \ucd9c\ubc1c\ud558\uc138\uc694?":L"When are you setting off?");
                return say(b.place(lines[j].place,ko),g::When);
            }
        }
    }
    if(topic.kind==g::Place && !w.here.visiting){
        out.source=g::Knows;
        float dx=0,dz=0;
        std::wstring landmark;
        if(topic.id==g::Marked){dx=w.tx-w.who.x;dz=w.tz-w.who.z;}
        else {
            const int at=t.directory.nearest(t.net,topic.id,w.who.x-kX0,w.who.z-kZ0,w.who.minute%1440);
            if(at<0)return false;
            const auto& p=t.places[at];dx=p.x+kX0-w.who.x;dz=p.z+kZ0-w.who.z;
            landmark=b.place(at,ko);out.destination=at;
#ifdef CITY_ROOMS
            float hours_[28];
            if(rooms_board(at,hours_))g::board(out,hours_,day,w.who.minute%1440);
#endif
            const auto role=front::role(t.net.places[at]);
            if(role==front::Keeper || role==front::Queue || role==front::Second){
                const auto hours=front::hours(front::number(t.net.places[at]),day,year::holiday(day) || almanac::date(day).weekday==6,year::now().rain);
                const auto hour=w.who.minute/60.f;
                out.shut=hour<hours.first || hour>=hours.last;
                out.soon=!out.shut && hours.last-hour<.5f;
            }
        }
        return g::direction(w.here,topic,a,dx,dz,landmark.c_str(),out);
    }
    return false;
}
// The enthusiast can supply a landmark, then the distance and direction again.
bool more_here(void* context,const ground::Claim& first,int n,ground::Claim& out){
    if(first.topic.kind!=ground::Place || first.aspect!=ground::Where || n>4 || n==1)return false;
    auto& w=*static_cast<Witness*>(context);
    ground::Claim detail;
    if(n==2 && claim_for(context,first.topic,ground::What,detail)){
        const auto count=std::wcslen(detail.words)+std::wcslen(first.words);
        if(count>180)return false;
        swprintf_s(out.words,L"%s %s",detail.words,first.words);
    }else{
        if(std::wcslen(first.words)>148)return false;
        const auto* extra=n==3?(w.here.ko?L"\uc81c\uac00 \uc190\uc73c\ub85c \uac00\ub9ac\ucf1c \ubcfc\uac8c\uc694.":L"Here, let me point it out."):
            (w.here.ko?L"\ub610 \ubb3c\uc5b4\ubcf4\uc154\ub3c4 \ub3fc\uc694.":L"Ask again if you like.");
        swprintf_s(out.words,L"%s %s",first.words,extra);
    }
    return true;
}
}
ground::Facts life_ground(const Chat& who,bool ko,ground::Here& h){
    witness={};
    auto& w=witness;
    w.who=who;
    const auto c=who.citizen;
    h.citizen=c;h.minute=minds::ready()?minds::clock():who.days*1440.+who.minute;
    t.book.prepare(c); // also when he initiates
    h.seed=c*2654435761u+uint32_t(h.minute/60);h.age=t.book.age(c);h.ko=ko;h.rain=who.rain;
    ground::calendar(h,citizens::day_of_year(who.days));
    h.courtesy=t.book.courtesy(c);
    if(auto tr=t.book.temper(c)){h.war=tr[2];h.tal=tr[3];h.pat=tr[6];h.pri=tr[8];h.odd=tr[9]>55;}
    h.visiting=world::has(t.book.ways(c),"visitor");
    h.foreign=world::has(t.book.ways(c),"foreign");
    h.suspicious=world::has(t.book.ways(c),"title=guard") || world::has(t.book.ways(c),"title=constable");
    w.planned=life_place(who,w.line,w.there,w.place);
    const int slot=t.folk.slot_of(c);
    minds::Glance local{};
    const bool nearby=minds::ready() && minds::glance(minds::slot_of(c),local) && local.citizen==c && local.state && local.bond;
    if(slot>=0){
        const auto& person=t.folk[slot];
        h.hurry=person.doing==walkers::Hurry;
        h.carrying=(person.extra & walkers::Bag)!=0;
        h.reading=person.act==ActRead || person.act==ActSitRead;
        h.withChild=person.with>=0 && person.with<t.folk.size() && (t.folk[person.with].extra & walkers::Child);
        h.canLead=minds::ready() && !h.withChild && h.age>=18 && person.doing!=walkers::Sit;
        for(int j=0;j<t.folk.size();++j){
            auto& other=t.folk[j];
            if(j==slot || other.hid || other.id>=uint32_t(t.book.citizens()) || t.book.age(other.id)<18 ||
               other.doing!=walkers::Stand || other.place<0 || unsigned(other.place)>=t.net.places.n ||
               std::hypot(other.now.x-person.now.x,other.now.z-person.now.z)>6*434)continue;
            auto& near_=t.net.places[other.place];
            if(std::hypot(other.now.x-near_.x,other.now.z-near_.z)>2*434)continue;
            const bool woman=t.book.woman(other.id);
            if(near_.kind==traffic::BusStop || near_.kind==traffic::Bench || near_.kind==traffic::Phone){
                const wchar_t* where=near_.kind==traffic::BusStop?(ko?L"\uc815\ub958\uc7a5":L"the bus stop"):
                    near_.kind==traffic::Bench?(ko?L"\ubca4\uce58":L"the bench"):(ko?L"\uacf5\uc911\uc804\ud654":L"the phone box");
                if(ko)swprintf_s(h.other,L"%ls \uc606\uc5d0 \uc11c \uacc4\uc2e0 \ubd84",where);
                else swprintf_s(h.other,L"the %ls by %ls",woman?L"woman":L"man",where);
                break;
            }
        }
        h.looks=person.eyes==minds::LookLara;
        if(person.doing==walkers::Sit)h.seat=ground::Bench;
        if(person.doing==walkers::Queue)h.seat=ground::Queue;
        if(nearby){
            if(local.waits>0 && h.seat==ground::Street)h.seat=ground::Queue;
            h.hurry=h.hurry || local.late;
        }
    }
    if(w.planned && w.there && w.line.place<t.places.size()){
        const auto kind=t.places[w.line.place].kind;
        h.working=w.line.purpose==walkers::ToWork;
        if(kind==traffic::BusStop)h.seat=ground::Stop;
        else if(kind==traffic::Pub)h.seat=ground::Pub;
        else if(kind==traffic::Cafe || kind==traffic::Shop)h.seat=ground::Counter;
    }
    const auto fameHere=fame::knows(c,h.minute);
    h.known=fameHere.face;h.halfKnown=fameHere.name && !h.known;
    h.woman=t.book.woman(c);h.shopkeeper=world::has(t.book.ways(c),"title=shopkeeper");
    if(w.planned){
        walkers::Line day[32];
        const int n=t.book.day(c,t.book.plan(who.days),day,32);
        const int now=who.minute<240?who.minute+1440:who.minute;
        for(int j=0;j+1<n;++j)if(day[j].place==w.line.place &&
             day[j].from*60<=now && day[j+1].from*60>now){
            h.arrived=int(day[j].from*60);h.nextPlace=day[j+1].place;
            if(j && now-day[j].from*60<15)h.previous=day[j-1].place;
            h.leaving=int(day[j+1].from*60);
            if(h.working){
                h.came=h.arrived;h.off=h.leaving;               // a break of up to two and a half hours is a break
                for(int k=j-1;k>=0;--k)if(day[k].purpose==walkers::ToWork && h.came-int(day[k+1].from*60)<=150)h.came=int(day[k].from*60);
                for(int k=j+1;k+1<n;++k)if(day[k].purpose==walkers::ToWork && int(day[k].from*60)-h.off<=150)h.off=int(day[k+1].from*60);
            }
            break;
        }
    }
    if(minds::ready()){
        auto bond=nearby?*local.bond:minds::bond(c);h.liking=bond.liking;h.admiration=bond.admiration;h.trust=bond.trust;h.met=bond.talks>0;
        w.state=nearby?*local.state:minds::state(c,h.minute);h.sad=w.state.seems==minds::Low && w.state.sign>=minds::kPlain;
        h.lonely=w.state.need[minds::Company]>=62;h.drunk=w.state.mood==minds::Tipsy;
        h.cross=w.state.seems==minds::Cross;
        w.n=minds::memories(c,h.minute,w.seen,12);
        minds::News news[6];
        for(int i=0,n=minds::heard(c,h.minute,news,6);i<n;++i){
            if(!news[i].hops)continue;
            bool seen=false;
            for(int k=0;k<w.n;++k)if(w.seen[k].deed==news[i].deed)seen=true;
            if(seen)continue;
            auto& m=w.seen[w.n++];
            m.deed=news[i].deed;m.from=news[i].from;m.when=news[i].when;m.hops=news[i].hops;
            m.twist=news[i].twist;m.source=minds::WasTold;
        }
        for(int i=0;i<w.n;++i){
            auto& m=w.seen[i];minds::Deed d{};
            if(!minds::deed_of(m.deed,d) || m.depth==minds::Hazy || d.kind==minds::Talked)continue;
            if(!m.hops && d.who==minds::kLara && d.to==minds::as_who(c) && h.shared.kind==ground::None && h.minute-m.when<1440){
                h.shared={ground::Event,m.deed};h.wronged=minds::harmful(d.kind);
            }
            if(h.visible.kind==ground::None && !m.hops && h.minute-d.minute<8 && std::hypot(d.x+kX0-who.x,d.z+kZ0-who.z)<30*434)
                h.visible={ground::Event,m.deed};
        }
    }
    if(map_talk_target(w.tx,w.tz))h.marked={ground::Place,ground::Marked};
    w.here=h;
    return {&w,claim_for,record_talk,holds_here,kin_of,more_here};
}
void life_typed(const wchar_t* text){witness.typed=text;}
