// Neighbours decide on the first beat. Only an uninterrupted reply commits the exchange.
namespace neighbourTalk {
using namespace neighbours;
namespace j=borough::journal;
enum Topic { SmallTalk, Reunion, Invite, Tell, Row, Truce, Friends, Revisit };
struct Pitch {
    Topic kind=SmallTalk;
    int speaker=-1;
    uint32_t at=0;
    Note report{};
};
Pitch pitch[street::capacity];
std::wstring timeOf(uint32_t minute){
    wchar_t out[8]{};
    swprintf_s(out,L"%02u:%02u",minute/60%24,minute%60);
    return out;
}
bool hasFinal(const std::wstring& s){
    return !s.empty() && s.back()>=0xac00 && s.back()<=0xd7a3 && (s.back()-0xac00)%28;
}
std::wstring person(Id id,bool ko,int speaker=-1,bool polite=false){
    if(ko && speaker>=0 && id!=player){
        static const std::map<std::string,std::wstring> calls{
#include "../build/resident_calls.inc"
        };
        auto found=calls.find(j::identity(j::key(speaker))+"/"+j::identity(id));
        if(found!=calls.end())return found->second;
    }
    if(id==player)return ko?L"\ub77c\ub77c":L"Lara";
    int i=j::slot(id);
    if(i>=0)return borough::name(i)+(ko && polite?L" \uc528":L"");
    return ko?L"\uc5b4\ub5a4 \ubd84":L"someone";
}
std::wstring rumour(const Note& n,bool ko,bool direct,int speaker){
    const auto who=person(n.subject,ko,speaker);
    const auto when=timeOf(n.when);
    if(direct && n.kind==Sight && !n.subject)return ko?L"\uc9c1\uc811 \ubd24\ub294\ub370 \ub204\uad70\uc9c0\ub294 \ubab0\ub77c\uc694.":L"I saw it, but not who.";
    if(direct && n.kind==Sight)return ko?when+L"\ucbe4 \uc3dc \uc0ac\ub78c, "+who+L" \ub9de\uc544\uc694. \uc81c\uac00 \ubd24\uc5b4\uc694.":
        L"I saw "+who+L" fire it at "+when+L".";
    if(direct && n.kind==Sound)return ko?when+L"\ucbe4 \ucd1d\uc18c\ub9ac\uac00 \ub0ac\uc5b4\uc694. \ub204\uad70\uc9c0\ub294 \ubabb \ubd24\uc5b4\uc694.":
        L"I heard a shot at "+when+L". Didn't see who.";
    auto from=person(n.teller,ko,speaker,true);
    auto origin=n.origin==n.teller?L"":ko?L" \ucc98\uc74c \ub9d0\ud55c \uac74 "+person(n.origin,ko,speaker,true)+L"\uc785\ub2c8\ub2e4.":
        L" It came from "+person(n.origin,ko)+L" originally.";
    if(!n.subject)return (ko?from+L" \ub9d0\ub85c\ub294 "+when+L"\ucbe4 \ucd1d\uc18c\ub9ac\uac00 \ub0ac\ub300\uc694.":
        from+L" told me about a bang at "+when+L".")+origin;
    return (ko?from+L"\ud55c\ud14c \ub4e4\uc5c8\uc5b4\uc694. "+when+L"\ucbe4 "+who+(hasFinal(who)?L"\uc774\uc5c8":L"\uc600")+L"\ub300\uc694. \uc9c1\uc811 \ubcf4\uc9c4 \ubabb\ud588\uc5b4\uc694.":
        from+L" said it was "+who+L" at "+when+L". I didn't see it myself.")+origin;
}
bool nearSpot(int i,const Appointment& d,float limit){
    const auto a=street_pose(item_at(i));
    return std::hypot(a.x-d.x,a.z-d.z)<=limit;
}
crowd::Profile character(int i){
    for(size_t k=0;k<g_npc.size();++k)if(g_npc[k].item==i)return social::traits(i,g_script.npcs[k]);
    return crowd::profile(i);
}
void pairEvent(int a,int b,Kind kind,int gain){
    const auto temperament=character(a);
    if(kind==Dispute)gain-=(temperament.aggression-40)/5;
    if(kind==Conversation || kind==Peace)gain+=(temperament.warmth-50)/12;
    auto& book=*j::bound[a];
    int prior=j::affinity(a,b);
    book.bond(j::key(b),prior).change(gain,j::clock());
    book.add({j::clock(),j::key(b),0,0,kind},j::clock(),j::options);
    j::dirty=true;
}
bool exchange(int a,int b,bool second,bool shaken){
    if(!j::key(a) || !j::key(b) || !j::active[a] || !j::active[b])return false;
    auto& first=*j::bound[a];auto& other=*j::bound[b];
    auto now=j::clock();
    auto& p=pitch[a];
    const bool ko=!_wcsicmp(g_lang,L"ko");
    const auto A=street_pose(item_at(a)),B=street_pose(item_at(b));
    const int score=j::affinity(a,b);
    const auto* tie=first.find(other.owner);
    const auto visits=tie?tie->visits:0;
    if(shaken)p={};
    if(!second){
        p={};
        if(!shaken && j::together(a,b) && nearSpot(a,first.date,1250) && nearSpot(b,first.date,1250))
            p.kind=Reunion;
        else if(!shaken && (score<0 || j::affinity(b,a)<0))
            p.kind=visits%3==1 || (visits && character(a).warmth>65)?Truce:Row;
        else if(!shaken){
            if(const auto* n=first.tell(other,now))p={Tell,a,now,*n};
            else if(const auto* m=other.tell(first,now))p={Tell,b,now,*m};
            else if(const auto* r=first.revisit(other,now,j::options))p={Revisit,a,now,*r};
            else if(const auto* t=other.revisit(first,now,j::options))p={Revisit,b,now,*t};
            else if(!first.date.peer && !other.date.peer && now>=first.nextInvite && now>=other.nextInvite &&
                    (score>=12 || (visits%4==0 && character(a).warmth>=68)) && std::hypot(A.x-B.x,A.z-B.z)<2150)p={Invite,a,now+6+unsigned((a+b)%5),{}};
            else if(visits>=2 && (visits+unsigned(a+b))%9==0)p.kind=Row;
            else if(score>=26 && visits%2==0)p.kind=Friends;
        }
        if(cfg_testing())log("town: talk %d %d topic %d affinity %d",a,b,int(p.kind),score);
    }
    const int speaker=second?b:a;
    std::wstring words;
    switch(p.kind){
    case Tell:
        if(p.speaker==speaker)words=rumour(p.report,ko,true,speaker);
        else if(second)words=ko?L"\uc54c\uaca0\uc5b4. \ub0b4\uac00 \ubcf8 \uac83\ucc98\ub7fc \ub9d0\ud558\uc9c4 \uc54a\uc744\uac8c.":L"Right. I'll say I heard it from you.";
        else words=ko?L"\uc544\uae4c \ubb34\uc2a8 \uc77c \uc788\uc5c8\uc5b4?":L"What was all that about earlier?";
        break;
    case Revisit:
        if(p.speaker==speaker)words=ko?L"\uadf8\ub54c \ub124\uac00 \ub4e4\ub824\uc900 \uc598\uae30, \uc544\uc9c1\ub3c4 \uc0dd\uac01\ub098.":L"I keep thinking about what you told me.";
        else words=ko?L"\ub098\ub3c4 \uadf8\ub0a0 \uc77c\uc774 \uc790\uafb8 \ub5a0\uc62c\ub77c.":L"That day keeps coming back to me too.";
        break;
    case Invite:
        if(second)words=ko?L"\uc88b\uc544. \ucc28\ub294 \ub124\uac00 \uc0ac\ub294 \uac78\ub85c.":L"Done. Tea is on you.";
        else words=ko?timeOf(p.at)+L"\uc5d0 \uc5ec\uae30\uc11c \ub2e4\uc2dc \ubcfc\uae4c?":L"Same spot at "+timeOf(p.at)+L"?";
        break;
    case Reunion:
        words=second?(ko?L"\ucc28 \uc0b0\ub2e4\uba70. \uc2dc\uacc4\uae4c\uc9c0 \ub9de\ucdb0 \ub480\uc9c0.":L"You promised tea. I set my watch."):
                     (ko?L"\uc57d\uc18d \uc2dc\uac04 \ub531 \ub9de\ucdb0 \uc654\ub124!":L"Bang on time for once!");
        break;
    case Row:
        words=second?(ko?L"\ube4c\ub824 \uac04 \ub3c8\ubd80\ud130 \ub3cc\uc544\uc624\uba74.":L"Right after my fiver turns up."):
                     (ko?L"\ub4dc\ub9b4 \uc7a0\uae50\ub9cc \ube4c\ub824\uc904\ub798?":L"Borrow your drill for a minute?");
        break;
    case Truce:
        words=second?(ko?L"\ucd08\ucf54 \ubb3b\uc740 \uac70\uba74 \uc0dd\uac01\ud574 \ubcf4\uc9c0.":L"Chocolate ones? Might manage it."):
                     (ko?L"\ube44\uc2a4\ud0b7 \uc0ac \uc654\uc5b4. \uc774\uc81c \ud654\ud574\ud560\uae4c?":L"Brought digestives. Truce then?");
        break;
    case Friends:
        words=second?(ko?L"\ucca0\ud1b5\uac19\uc774 \uc9c0\ud0ac\uac8c. \uc544\ub9c8\ub3c4.":L"Safe as houses. Mostly."):
                     (ko?L"\ub098 \uc5c6\ub294 \ub3d9\uc548 \uc5f4\uc1e0 \uc880 \ub9e1\uc544\uc904\ub798?":L"Mind the spare key while I'm off?");
        break;
    default:break;
    }
    if(second && std::hypot(A.x-B.x,A.z-B.z)<=2430 && spar_clear(item_at(a),item_at(b))){
        Kind event=Conversation;
        int gain=shaken?9:4;
        if(p.kind==Reunion && j::together(a,b)){
            first.date={};other.date={};gain=16;event=Kept;
            if(cfg_testing())log("town: kept appointment %d %d at %u",a,b,now);
        }else if(p.kind==Invite && book(first,other,now,p.at,int((A.x+B.x)/2),int((A.z+B.z)/2),j::options)){
            if(cfg_testing())log("town: booked %d %d due %u",a,b,p.at);
        }else if(p.kind==Tell){
            int listener=p.speaker==a?b:a;
            auto& dest=*j::bound[listener];
            if(auto available=j::bound[p.speaker]->tell(dest,now)){
                if(!available->same(p.report) || p.report.when!=available->when)return true;
                j::discuss(p.speaker,p.report.kind,p.report.when);
                dest.receive(p.report,j::key(p.speaker),now,j::options);
                if(cfg_testing())log("town: report from %d to %d origin %d hops %d",p.speaker,listener,j::slot(p.report.origin),int(p.report.hops+1));
            }
        }else if(p.kind==Revisit){
            int from=p.speaker==a?b:a;
            const auto& source=*j::bound[from];
            auto* n=j::bound[p.speaker]->revisit(source,now,j::options);
            if(!n || !n->same(p.report) || n->when!=p.report.when)return true;
            if(auto* m=source.shared(*n,now,j::options)){
                j::discuss(p.speaker,n->kind,n->when);
                j::discuss(from,m->kind,m->when);
            }
        }else if(p.kind==Row){event=Dispute;gain=-22;}
        else if(p.kind==Truce){event=Peace;gain=42;}
        pairEvent(a,b,event,gain);
        pairEvent(b,a,event,gain>0?gain+1:gain-2);
    }
    if(!words.empty())borough::record(speaker,borough::name(speaker),words);
    return !words.empty();
}
} // namespace neighbourTalk
