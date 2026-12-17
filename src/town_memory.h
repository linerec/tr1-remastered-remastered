// Westborough, in game minutes. No engine pointers or player text in a saved book.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <type_traits>
namespace trmod { namespace neighbours {
using Id=uint32_t;
constexpr Id player=1;
constexpr unsigned seats=240, detail=48, summaries=12, ties=8;
constexpr uint32_t day=1440;
inline Id hash(const void* data,size_t n){
    uint32_t h=2166136261u;
    auto p=static_cast<const uint8_t*>(data);
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
inline int bounded(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
struct Policy {
    int days=14, hours=2, threshold=24, batch=8, radius=7;
    int dailyDays=1, vividDays=7, vividHours=24, hazeHours=24;
    void limit(){
        days=bounded(days,1,90);
        dailyDays=bounded(dailyDays,1,days);
        vividDays=bounded(vividDays,dailyDays,days);
        hours=bounded(hours,1,24);
        vividHours=bounded(vividHours,1,(std::min)(168,vividDays*24));
        hazeHours=bounded(hazeHours,1,72);
        threshold=bounded(threshold,8,44);
        batch=bounded(batch,2,threshold-3);
        radius=bounded(radius,3,16);
    }
    Policy personal(Id id) const {
        Policy p=*this;
        p.threshold=bounded(threshold+int(id%9)-4,6,int(detail));
        p.batch=bounded(batch+int(id/9%5)-2,1,p.threshold-2);
        return p;
    }
};
enum Kind:uint8_t { Empty, Sound, Sight, Report, Conversation, Promise, Kept, Lapsed, Dispute, Peace, StoodUp, Spoke, Hurt, Forgiven, Resented };
// Salience affects recall, never the evidence or its source.
enum class Focus:uint8_t { None, Duty, Danger, People, Conflict, Gossip };
struct Interests {
    Focus focus=Focus::None;
    uint8_t courage=50, aggression=50, warmth=50;
    int emphasis(Kind k)const{
        switch(k){
        case Sight:case Sound:return 2*(focus==Focus::Danger)+(courage<40);
        case Report:return 2*(focus==Focus::Gossip)+(warmth>=75);
        case Spoke:case Conversation:return (focus==Focus::People)+(warmth>=75);
        case Promise:case Kept:case Lapsed:case StoodUp:
            return 2*(focus==Focus::Duty)+(k==StoodUp?aggression>=60:warmth>=75);
        case Peace:case Forgiven:return 2*(focus==Focus::People)+(warmth>=65);
        case Dispute:case Hurt:case Resented:return 2*(focus==Focus::Conflict)+(aggression>=60);
        default:return 0;
        }
    }
};
struct OldNote {
    uint32_t when=0;
    Id subject=0,teller=0,origin=0;
    Kind kind=Empty;
    uint8_t hops=0;
    uint16_t count=1;
};
struct Note {
    uint32_t when=0;
    Id subject=0,teller=0,origin=0;
    Kind kind=Empty;
    uint8_t hops=0;
    uint16_t count=1;
    uint32_t reviewed=0;
    uint8_t repeats=0,reviews=0;
    bool same(const Note& a)const{
        return kind==a.kind && subject==a.subject && teller==a.teller && origin==a.origin && hops==a.hops;
    }
    bool salient()const{
        return firstHand() || kind==Kept || kind==Dispute || kind==Peace || kind==StoodUp ||
               kind==Hurt || kind==Forgiven || kind==Resented;
    }
    bool firstHand()const{return kind==Sound || kind==Sight;}
};
struct Bond {
    Id other=0;
    uint32_t last=0;
    int score=0;
    unsigned visits=0;
    void change(int by,uint32_t now){
        last=now;
        score=bounded(score+by,-100,100);
        visits=(std::min)(visits+1,65535u);
    }
};
struct Appointment {
    Id peer=0;
    uint32_t due=0;
    int x=0,z=0;
    uint32_t waited=0;
    bool ready(uint32_t now)const{return peer && now>=due && now<=due+8;}
};
// stamp is used only to expire the trace. It never leaves the game.
struct Trace {
    uint32_t stamp=0;
    Id teller=0,origin=0;
    Kind kind=Empty;
};
template<class N> struct Record {
    Id owner=0;
    uint32_t updated=0,nextInvite=0;
    N recent[detail]{},archive[summaries]{};
    Bond bonds[ties]{};
    Appointment date{};
};
using OldEntries=Record<OldNote>;
using Entries=Record<Note>;
struct Book : Entries {
    Interests interests{};
    Trace faint[12]{};
    uint32_t lastMerge=0;
    int size()const{int n=0;while(n<int(detail) && recent[n].kind)++n;return n;}
    const Bond* find(Id who)const{
        for(const auto& b:bonds)if(who && b.other==who)return &b;
        return nullptr;
    }
    Bond& bond(Id who,int initial=0){
        auto* slot=&bonds[0];
        for(auto& b:bonds){
            if(b.other==who)return b;
            if(!b.other || (slot->other && b.last<slot->last))slot=&b;
        }
        *slot={who,0,initial,0};
        return *slot;
    }
    const Bond* latest()const{
        const Bond* best=nullptr;
        for(const auto& b:bonds)if(b.other && (!best || best->last<b.last))best=&b;
        return best;
    }
    template<class F> const Note* newest(F matches)const{
        const Note* best=nullptr;
        auto consider=[&](const Note& n){
            if(n.kind && (!best || n.when>best->when || (n.when==best->when && !best->subject && n.subject)) && matches(n))best=&n;
        };
        for(auto& n:recent){if(!n.kind)break;consider(n);}
        for(auto& n:archive)consider(n);
        return best;
    }
    const Note* personal()const{
        auto important=newest([](const Note& n){return n.kind>=Hurt;});
        return important?important:newest([](const Note& n){return n.kind==Spoke;});
    }
    // Additional days come from the individual, separate occurrences, and
    // actual conversations. Neither asking nor telling resets the event clock.
    int extra(const Note& n)const{
        return interests.emphasis(n.kind)+n.repeats+n.reviews;
    }
    int daysFor(const Note& n, const Policy& p)const{
        return (std::min)(p.days,(n.salient()?p.vividDays:p.dailyDays)+extra(n));
    }
    bool canRecall(const Note& n,uint32_t now)const{
        return n.when<now && n.reviews<3 && (!n.reviewed || (now>=n.reviewed && now-n.reviewed>=90));
    }
    bool recall(Kind kind,uint32_t when,uint32_t now,const Policy& settings){
        if(!kind || !when)return false;
        auto mark=[&](Note& n){
            if(n.when!=when || n.kind!=kind || !canRecall(n,now) ||
               now-n.when>=day*daysFor(n,settings))return false;
            ++n.reviews;
            n.reviewed=now;
            return true;
        };
        for(auto& n:recent)if(mark(n))return true;
        for(auto& n:archive)if(mark(n))return true;
        return false;
    }
    // Same kind and subject, separated in time. A repeated rumour is
    // conversation, never another experience of the incident itself.
    void reinforce(Note& n){
        if(n.kind==Report)return;
        auto match=[&](const Note& m){
            return n.same(m) && n.when>=m.when+5;
        };
        if(auto old=newest(match)){
            n.repeats=uint8_t((std::min)(3,old->repeats+1));
            const auto previous=old->when;
            for(auto& m:recent)if(m.when==previous && match(m))m.repeats=n.repeats;
            for(auto& m:archive)if(m.when==previous && match(m))m.repeats=n.repeats;
        }
    }
    // Separate accounts from different minutes remain distinct. When
    // space is tight prefer salient or rehearsed accounts of similar age.
    void fold(const Note& note){
        const int start=note.salient()?6:0;
        Note* slot=&archive[start];
        auto rank=[&](const Note& n){return n.when+day*extra(n);};
        for(int k=start;k<start+6;++k){
            auto& n=archive[k];
            if(n.same(note) && (n.when==note.when || (!n.firstHand() && n.kind!=Report))){
                const auto count=uint16_t((std::min)(65535,int(n.count)+note.count));
                const auto repeats=(std::max)(n.repeats,note.repeats);
                if(n.when<note.when)n=note;
                n.count=count;
                n.repeats=repeats;
                return;
            }
            if(!n.kind || (slot->kind && rank(n)<rank(*slot)))slot=&n;
        }
        if(!slot->kind || rank(*slot)<=rank(note))*slot=note;
    }
    const Trace* faded(Kind kind)const{
        const Trace* last=nullptr;
        for(const auto& n:faint)if(n.kind==kind && (!last || last->stamp<n.stamp))last=&n;
        return last;
    }
    unsigned fadedMask()const{
        unsigned mask=0;
        for(const auto& n:faint)if(n.kind)mask|=1u<<unsigned(n.kind);
        return mask;
    }
    void fade(const Note& n){
        // Do not turn every passing exchange or expired invitation into a long-term memory.
        if(!n.salient() && n.kind!=Spoke && n.kind!=Report)return;
        auto* slot=&faint[0];
        for(auto& t:faint){
            if(!t.kind){slot=&t;break;}
            if(t.stamp<slot->stamp)slot=&t;
        }
        if(!slot->kind || slot->stamp<=n.when)
            *slot={n.when,n.teller,n.kind==Report?n.origin:0,n.kind};
    }
    void settle(uint32_t now,Policy p){
        if(now>=lastMerge && now-lastMerge<uint32_t(p.hazeHours)*60)return;
        lastMerge=now;
        for(int k=0;k<12;++k){
            auto& a=faint[k];
            if(!a.kind)continue;
            for(int l=k+1;l<12;++l){
                auto& b=faint[l];
                if(a.kind==b.kind && a.teller==b.teller && a.origin==b.origin){
                    a.stamp=(std::max)(a.stamp,b.stamp);
                    b={};
                }
            }
        }
    }
    // Linear in the bounded book size, independent of time spent away.
    void trim(uint32_t now,Policy p){
        const uint32_t end=day*p.days;
        for(auto& f:faint)if(f.kind && (f.stamp>now || now-f.stamp>=end))f={};
        auto forget=[&](const Note& n){
            if(n.when>now || now-n.when>=end)return true;
            if(now-n.when<day*daysFor(n,p))return false;
            fade(n);
            return true;
        };
        for(auto& n:archive)if(n.kind && forget(n))n={};
        int n=0;
        for(auto& entry:recent){
            if(!entry.kind)break;
            auto note=entry;
            entry={};
            if(forget(note))continue;
            if(now-note.when>=60u*(note.salient()?p.vividHours:p.hours)){
                fold(note);
                continue;
            }
            recent[n++]=note;
        }
        while(n>=p.threshold){
            for(int k=0;k<p.batch;++k){fold(recent[n-1]);recent[--n]={};}
        }
        settle(now,p);
    }
    void add(Note n,uint32_t now,const Policy& settings){
        if(!n.kind || n.when>now || now-n.when>=day*settings.days)return;
        const auto p=settings.personal(owner);
        trim(now,p);
        reinforce(n);
        int k=size();
        while(k && recent[k-1].when<n.when){recent[k]=recent[k-1];--k;}
        recent[k]=n;
        trim(now,p);
    }
    bool observe(uint32_t now,bool saw,Id who,const Policy& p){
        if(newest([&](const Note& n){
            return n.firstHand() && n.when==now && (!saw || (n.kind==Sight && n.subject==who));
        }))return false;
        add({now,saw?who:0,0,owner,saw?Sight:Sound},now,p);
        return true;
    }
    const Note* tell(const Book& listener,uint32_t now)const{
        return newest([&](const Note& n){
            if((!n.firstHand() && n.kind!=Report) || n.hops>=2 || n.origin==listener.owner ||
                n.teller==listener.owner || now<n.when || now-n.when>180)return false;
            return !listener.newest([&](const Note& other){
                if(n.when!=other.when)return false;
                // Hearing a sound and learning a name later are separate memories.
                return other.kind==Sight || (other.kind==Sound && !n.subject) ||
                    (other.kind==Report && (!n.subject || other.subject==n.subject));
            });
        });
    }
    // They may revisit what they *both* already know. Do not pass the
    // rumour on to a new listener or supply new details past the news window.
    const Note* shared(const Note& incident,uint32_t now,const Policy& p)const{
        return newest([&](const Note& n){
            return (n.firstHand() || n.kind==Report) && n.when==incident.when &&
                   n.origin==incident.origin && n.subject==incident.subject &&
                   canRecall(n,now) && now-n.when<day*daysFor(n,p) &&
                   now-(n.reviewed?n.reviewed:n.when)>=240;
        });
    }
    const Note* revisit(const Book& other,uint32_t now,const Policy& p)const{
        return newest([&](const Note& n){
            return n.kind==Report && n.teller==other.owner && canRecall(n,now) &&
                   now-n.when<day*daysFor(n,p) && now-(n.reviewed?n.reviewed:n.when)>=240 &&
                   other.shared(n,now,p);
        });
    }
    void receive(Note n,Id from,uint32_t now,const Policy& p){
        if(!from || from==owner || n.origin==owner || n.hops>=2 || now<n.when || now-n.when>180)return;
        // A listener starts with their own strength and no inherited reviews.
        add({n.when,n.subject,from,n.origin,Report,uint8_t(n.hops+1)},now,p);
    }
    // A single elapsed-time step, even if an entire season was missed.
    void wake(uint32_t now,const Policy& p){
        trim(now,p.personal(owner));
        for(auto& b:bonds)if(b.other){
            if(b.last>now || now-b.last>=day*p.days){b={};continue;}
            int delta=int(now/day)-int((std::max)(updated,b.last)/day);
            if(delta>0)b.score-=bounded(b.score,-delta,delta);
        }
        if(date.peer && now>date.due+8){
            // An unobserved appointment cannot prove that the other party was absent.
            bool missed=date.waited && date.waited>=date.due+6 && now<=date.due+10;
            if(missed)bond(date.peer).change(-18,now);
            add({date.due+8,date.peer,0,0,missed?StoodUp:Lapsed},now,p);
            date={};
        }
        updated=now;
    }
};
inline bool book(Book& a,Book& b,uint32_t now,uint32_t due,int x,int z,const Policy& p){
    if(!a.owner || !b.owner || a.owner==b.owner || a.date.peer || b.date.peer || due<=now ||
       a.nextInvite>now || b.nextInvite>now)return false;
    a.date={b.owner,due,x,z};b.date={a.owner,due,x,z};
    a.nextInvite=b.nextInvite=due+55;
    a.add({now,b.owner,0,0,Promise},now,p);
    b.add({now,a.owner,0,0,Promise},now,p);
    return true;
}
inline bool mutual(const Book& a,const Book& b,uint32_t now){
    return a.date.ready(now) && a.date.peer==b.owner && b.date.peer==a.owner && a.date.due==b.date.due;
}
struct World {
    uint32_t minute=480;
    Policy settings{};
    Book books[seats]{};
    Book* bind(Id id){
        if(id<=player)return nullptr;
        for(auto& b:books)if(b.owner==id)return &b;
        for(auto& b:books)if(!b.owner){b.owner=id;return &b;}
        return nullptr;
    }
};
struct LegacyFile {
    uint32_t magic,checksum,minute;
    int days,hours,threshold,batch,radius;
    OldEntries old[seats];
};
static_assert(sizeof(LegacyFile)==326432,"preserve version 1 on disk");
struct PreviousBook : OldEntries {
    Trace faint[12]{};
    uint32_t lastMerge=0;
};
struct PreviousFile {
    uint32_t magic,checksum,minute;
    Policy settings;
    PreviousBook old[seats];
};
static_assert(sizeof(PreviousFile)==373488,"preserve version 2 on disk");
struct File {
    uint32_t magic=0x334d4257,checksum=0;
    World world{};
    void seal(){checksum=hash(&world,sizeof(world));}
    static Note expand(const OldNote& n){
        return {n.when,n.subject,n.teller,n.origin,n.kind,n.hops,n.count};
    }
    static void convert(Book& b,const OldEntries& old){
        b=Book{};
        b.owner=old.owner;b.updated=old.updated;b.nextInvite=old.nextInvite;b.date=old.date;
        for(unsigned i=0;i<ties;++i)b.bonds[i]=old.bonds[i];
        for(unsigned i=0;i<detail;++i)b.recent[i]=expand(old.recent[i]);
        for(const auto& n:old.archive)if(n.kind)b.fold(expand(n));
    }
    bool upgrade(const PreviousFile& raw){
        if(raw.magic!=0x324d4257 ||
           raw.checksum!=hash(reinterpret_cast<const uint8_t*>(&raw)+8,sizeof(raw)-8))return false;
        magic=0x334d4257;
        world.minute=raw.minute;
        world.settings=raw.settings;
        for(unsigned k=0;k<seats;++k){
            auto& b=world.books[k];
            convert(b,raw.old[k]);
            for(unsigned i=0;i<12;++i)b.faint[i]=raw.old[k].faint[i];
            b.lastMerge=raw.old[k].lastMerge;
        }
        seal();
        return valid();
    }
    bool upgrade(const LegacyFile& raw){
        if(raw.magic!=0x314d4257 ||
           raw.checksum!=hash(reinterpret_cast<const uint8_t*>(&raw)+8,sizeof(raw)-8))return false;
        magic=0x334d4257;
        world.minute=raw.minute;
        Policy settings={raw.days,raw.hours,raw.threshold,raw.batch,raw.radius};
        settings.limit();
        if(settings.days!=raw.days || settings.hours!=raw.hours || settings.threshold!=raw.threshold ||
           settings.batch!=raw.batch || settings.radius!=raw.radius)return false;
        world.settings=settings;
        for(unsigned k=0;k<seats;++k){
            convert(world.books[k],raw.old[k]);
        }
        seal();
        return valid();
    }
    bool valid()const{
        if(magic!=0x334d4257 || checksum!=hash(&world,sizeof(world)) ||
           world.minute<480 || world.minute>20000000)return false;
        auto restricted=world.settings;restricted.limit();
        if(std::memcmp(&restricted,&world.settings,sizeof(Policy)))return false;
        for(const auto& b:world.books)if(b.owner){
            if(b.interests.focus>Focus::Gossip || b.interests.warmth>100 ||
               b.interests.courage>100 || b.interests.aggression>100 || b.lastMerge>world.minute)return false;
            for(auto& f:b.faint)if(f.kind>Resented || f.stamp>world.minute ||
                                    (f.kind==Report && (!f.teller || !f.origin)))return false;
            if(b.updated>world.minute || b.date.due>world.minute+1440)return false;
            for(const auto& e:b.bonds)if(e.score>100 || e.score< -100 || e.last>world.minute)return false;
            auto ok=[&](const Note& n){return n.kind<=Resented && n.hops<=2 && n.when<=world.minute &&
                n.repeats<=3 && n.reviews<=3 && n.reviewed<=world.minute &&
                (n.reviews?n.reviewed>n.when:!n.reviewed) && (n.kind!=Sound || !n.subject) && (n.kind!=Report || (n.teller && n.origin && n.hops));};
            for(auto& n:b.recent)if(!ok(n))return false;
            for(auto& n:b.archive)if(!ok(n))return false;
        }
        return true;
    }
};
static_assert(std::is_trivially_copyable<File>::value && sizeof(File)<512*1024,"bounded save");
} }
