#include "stage_rules.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace trmod::city::stage {
const char* const names[kThings]={"fuse","kioskkey","crank","accu","sluice","boxkey","seal1","seal2","seal3","seal4",
    "valvekey","shelterkey","token1","token2","token3","token4","token5","leaf1","leaf2","leaf3","leaf4","leaf5","lamp","ticket"};
int thing(View name) {
    for (int i=0;i<kThings;++i) if (name==names[i]) return i;
    return -1;
}
int district(View n) {
    if (n=="kc_walk" || n=="kc_halt" || n=="kc_cable") return 1;
    if (n=="kc_shed" || n=="kc_pits") return 2;
    if (n=="kc_storm" || n=="kc_drain") return 3;
    if (n=="kc_bath" || n=="kc_shaft" || n=="kc_hypo") return 4;
    if (n=="kc_river" || n=="kc_lock" || n=="kc_shelter") return 5;
    if (n=="kc_throat") return 7;
    return n.substr(0,3)=="kc_"?6:0;
}
uint64_t stamp(View s,uint64_t h) {
    for (unsigned char c:s) h=(h^c)*1099511628211ull;
    return h;
}
int Book::room(View name) const {
    for (int i=0;i<int(rooms.size());++i) if (rooms[i].name==name) return i;
    return -1;
}
int Book::flag(View name) const {
    for (int i=0;i<int(flags.size());++i) if (flags[i]==name) return i;
    return -1;
}
int Book::find(View name,Kind kind,int local,bool exact) const {
    int any=-1;
    for (int i=0;i<int(rows.size());++i) {
        const auto& r=rows[i];
        if ((r.kind!=kind && !(kind==Kind::Work && r.isWork())) || r.name!=name) continue;
        if (r.room==local) return i;
        any=any==-1?i:-2;
    }
    return exact?-1:any;
}
namespace {
[[noreturn]] void bad(const std::string& msg) { throw std::runtime_error(msg); }
bool digits(View n) { return n.find_first_not_of("0123456789")==View::npos; }
void bind(Row& a) {
    if (a.kind!=Kind::Use) return;
    const View n=a.name, tag=n.substr(0,3), item=n.substr(tag.size());
    if (tag=="st_") {
        a.key=thing(item);
        if (a.key<0 || a.key>=Lamp) bad(a.name);
    } else if (tag=="ss_") {
        if (item.size()!=2 || !digits(item)) bad(a.name);
        a.secret=std::atoi(a.name.c_str()+3)-1;
        if (a.secret<0 || a.secret>=15) bad(a.name);
    } else if (tag=="sg_") {
        if (item.size()!=1 || item[0]<'1' || item[0]>'5') bad(a.name);
        a.machine=item[0]-'0';
    } else if (tag=="sp_") {
        int i=0;
        for (View s:{"small","large","shells","magnum","uzi"}) {
            if (item.substr(0,s.size())==s && digits(item.substr(s.size()))) a.supply=i;
            ++i;
        }
        if (item=="pistols") a.supply=Pistols;
        if (item.substr(0,7)=="charge_" && item.size()>7 && digits(item.substr(7))) a.supply=Signals;
        if (a.supply<0) bad(a.name);
    }
}
struct Reader {
    Book& book;
    std::vector<std::string> words;
    size_t at=0;
    Rule r;
    std::string peek() const { return at<words.size()?words[at]:""; }
    bool eat(View t) { if (peek()!=t) return false; ++at; return true; }
    void need(const char* t) { if (!eat(t)) bad(std::string("expected ")+t+" before "+peek()); }
    std::string next() {
        if (at>=words.size()) bad("missing argument");
        return words[at++];
    }
    std::string name() {
        const auto s=next();
        if (s.size()>31 || s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=s.npos) bad(s);
        return s;
    }
    float number() {
        const auto s=next();
        char* end=nullptr;
        const float n=std::strtof(s.c_str(),&end);
        if (*end || !std::isfinite(n) || std::abs(n)>1000000) bad(s);
        return n;
    }
    int integer(int last) {
        const auto s=next();
        if (s.size()>6 || !digits(s)) bad(s);
        int i=std::atoi(s.c_str());
        if (i<1 || i>last) bad(s);
        return i;
    }
    int seconds() {
        const float t=number();
        if (t<=0) bad("duration");
        return (std::max)(1,int(t*30+.5f));
    }
    int key() {
        const auto s=name();
        const int k=thing(s);
        if (k<0) bad(s);
        return k;
    }
    int place() {
        const auto s=name();
        int p=book.room(s);
        if (p<0 || !book.rooms[p].section) bad(s);
        return p;
    }
    int row(const std::string& s,Kind k,bool local=false) {
        int i=book.find(s,k,r.room,local && r.room>=0);
        if (i<0) bad("unknown or ambiguous "+s);
        return i;
    }
    void scope(int room) {
        if (r.room>=0 && room!=r.room) bad("wrong room");
        r.room=room;
    }
    int flagId() {
        auto s=name();
        int i=book.flag(s);
        if (i>=0) return i;
        book.flags.push_back(s);
        return int(book.flags.size())-1;
    }
    void tests() {
        do {
            Condition c{Flag,eat("!"),-1};
            if (eat("have")) { c.test=Have; c.id=key(); }
            else if (eat("did")) { c.test=Did; c.id=row(name(),Kind::Use); }
            else if (eat("lit")) c.test=Lit;
            else if (eat("level")) {
                const int p=place();
                const auto n=name();
                c.id=book.find(n,Kind::Water,p,true);
                if (c.id<0) bad(n);
                if (eat("<")) c.test=Below;
                else if (eat(">")) c.test=Above;
                else if (eat("<=")) c.test=AtMost;
                else if (eat(">=")) c.test=AtLeast;
                else if (eat("==")) c.test=Equal;
                else { need("!="); c.test=Unequal; }
                c.height=number();
            } else c.id=flagId();
            r.tests.push_back(c);
        } while (eat("&"));
    }
    int animal() {
        const auto s=name();
        int i=0;
        for (View k:{"rat","coat","brolly","fish","inspector"}) { if (s==k) return i; ++i; }
        bad(s);
    }
    bool more() const { return at<words.size() && peek()!=";"; }
    void action() {
        const auto verb=next();
        Action a(Work);
        if (verb=="toggle" || verb=="work" || verb=="level" || verb=="shut") {
            if (verb=="toggle") { need("work"); a.verb=Toggle; }
            a.id=row(name(),Kind::Work);
            const auto& w=book.rows[a.id];
            if (r.room<0) r.room=w.room;
            if (verb=="level") {
                if (w.kind!=Kind::Water || w.high==w.low) bad(w.name);
                a.value=(number()-w.low)/(w.high-w.low);
            } else if (verb=="work") {
                a.value=number();
                if (eat("for")) a.ticks=seconds();
            }
            if (a.value<-.00001f || a.value>1.00001f) bad("work out of range");
            a.value=std::clamp(a.value,0.f,1.f);
        } else if (verb=="lamps") {
            a.verb=Lamps; a.id=place();
            if (r.room<0) r.room=a.id;
            if (eat("1")) a.value=1; else need("0");
        } else if (verb=="set" || verb=="clear") {
            a.verb=verb=="set"?Set:Clear; a.id=flagId();
        } else if (verb=="beast") {
            int k=animal();
            const std::string prefix="bt_"+words[at-1]+"_";
            do {
                int n=integer(9999);
                int i=row(prefix+std::to_string(n),Kind::Mark,true);
                scope(book.rows[i].room);
                Action wake(Beast,i,float(n)); wake.ticks=k;
                r.actions.push_back(wake);
            } while (more());
            return;
        } else if (verb=="calm") { a.verb=Calm; a.id=animal(); }
        else if (verb=="say" || verb=="sound") {
            a.verb=verb=="say"?Say:Sound; a.name=name();
            if (a.verb==Sound && eat("at")) {
                a.id=row(name(),Kind::Mark,true);
                scope(book.rows[a.id].room);
            }
        } else if (verb=="gate") {
            const int n=integer(5);
            if (r.on!=Use || book.rows[r.id].machine!=n || r.spends) bad("wrong machine");
            r.needs|=bit(Token1+n-1);
            a.verb=Gate; a.id=row("kg_"+std::to_string(n),Kind::Work,true); a.value=float(n);
        } else if (verb=="crumble") {
            a.verb=Crumble; a.name=name();
            for (auto k:{Kind::Mark,Kind::Use,Kind::Work}) {
                a.id=book.find(a.name,k,r.room,r.room>=0);
                if (a.id>=0) break;
            }
            if (a.id<0) bad(a.name);
            scope(book.rows[a.id].room);
        } else bad("unknown verb "+verb);
        r.actions.push_back(a);
    }
    void parse(View line) {
        std::string split;
        for (size_t i=0;i<line.size();++i) {
            char c=line[i];
            if (View(":;&!<>=").find(c)==View::npos) { split+=c; continue; }
            split+=' '; split+=c;
            if (i+1<line.size() && line[i+1]=='=') split+=line[++i];
            split+=' ';
        }
        std::istringstream in(split);
        for (std::string s;in>>s;) words.push_back(s);
        if (words.empty()) return;
        if (eat("room")) r.room=place();
        if (eat("use")) {
            r.id=row(name(),Kind::Use,true); scope(book.rows[r.id].room);
        } else if (eat("take")) {
            r.on=Take; r.id=key();
            const auto n=r.id==Lamp?"kc_lamp":r.id==Ticket?"kc_ticket":"st_"+std::string(names[r.id]);
            scope(book.rows[row(n,Kind::Use,true)].room);
        } else if (eat("enter")) { r.on=Enter; scope(place()); r.first=eat("first"); }
        else if (eat("leave")) { r.on=Leave; scope(place()); }
        else if (eat("near")) {
            r.on=Near; r.id=row(name(),Kind::Mark,true); scope(book.rows[r.id].room);
            r.radius=number(); if (r.radius<=0) bad("radius");
        } else if (eat("every")) { r.on=Every; r.interval=seconds(); }
        else { r.on=eat("always")?Always:When; need("when"); tests(); }
        if (eat("if")) tests();
        if (eat("needs")) {
            do { r.needs|=bit(key()); if (peek()==":" || peek()=="spends") break; eat("&"); } while (true);
            r.spends=eat("spends");
            if (r.spends && (r.needs&(tokens|bit(Lamp)))) bad("cannot spend lamp or token");
        }
        need(":");
        do { action(); } while (eat(";") && at<words.size());
        if (at!=words.size()) bad(peek());
        for (auto& c:r.tests) if (r.room<0 && c.test>=Below) r.room=book.rows[c.id].room;
        if (r.room<0) bad("add room prefix");
        r.tag=stamp(line,stamp(book.rooms[r.room].name));
        int mouths=0;
        for (auto& a:r.actions) if (a.verb==Beast && !a.ticks) ++mouths;
        for (auto& a:r.actions) if (a.verb==Beast && !a.ticks) a.group=mouths;
        book.rooms[r.room].rules.push_back(int(book.rules.size()));
        book.rules.push_back(std::move(r));
    }
};
}
bool Book::compile(View source,std::string& why) {
    int line=0;
    try {
        rules.clear();
        flags={"gate1","gate2","gate3","gate4","gate5","five","green","done","inspector","loan","ticket","lamp_parked"};
        for (auto& p:rooms) p.rules.clear(),p.rows.clear();
        for (int i=0;i<int(rows.size());++i) {
            auto& a=rows[i];
            if (unsigned(a.room)>=rooms.size()) bad(a.name);
            rooms[a.room].rows.push_back(i);
            bind(a);
        }
        while (!source.empty()) {
            ++line;
            const auto end=source.find('\n');
            auto s=source.substr(0,end);
            Reader{*this,{},0,{}}.parse(s.substr(0,s.find('#')));
            if (end==source.npos) break;
            source.remove_prefix(end+1);
        }
        std::vector<bool> known(flags.size());
        for (auto& r:rules) for (auto& a:r.actions) if (a.verb==Set || a.verb==Clear) known[a.id]=true;
        for (int i=Builtins;i<int(flags.size());++i) if (!known[i]) bad("undeclared "+flags[i]);
        return true;
    } catch (const std::runtime_error& e) {
        why="RULE line "+std::to_string(line)+" "+e.what();
        return false;
    }
}
}
