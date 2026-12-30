// JOY lines. The same crossing may get a new row number every time the town is fitted.
#include "pause.h"
#include "gaps.h"
#include "feelsound.h" // JOY sound
#include <algorithm>
#include <cmath>
#include <cstring>
#include "common.h"
#include "city_data.h"
#include "city_people.h"
#include "city_physics.h"
#include "hud.h"
#include "kept_file.h"
#include "keep.h" // DAGGER roofs

namespace trmod { namespace city { namespace gaps {
namespace {
struct Zone { float x,y,z,r; };
struct Gap { char name[20]; uint32_t text; uint16_t zones,flags; float seconds; uint32_t first; };
struct Words { uint32_t quarter; wchar_t en[64],ko[64]; };
static_assert(sizeof(Gap)==36 && sizeof(Zone)==16 && sizeof(Words)==260,"fit_j_gaps");
constexpr int capacity=512;
struct Book {
    unsigned magic=0x31504147, count=0;
    char names[capacity][20]={};
    uint32_t check=0;
} book;
struct Run { int next=0, ticks=0; bool found=false; };
struct Trail {
    const Gap* gap=nullptr;
    const Zone* zone=nullptr;
    const Words* words=nullptr;
    Run run[capacity];
    int count=0, page=-1, reading=0, showing=0, watch=0, speaker=-1, spoken=0;
    int queue[capacity]={}, begin=0, end=0;
    bool live=false;
    Zone last={}, finish={}, desk={};
} trail;
hud::Panel sheet;
hud::Said line;
std::wstring path;
bool dirty=false;
int retry=0;
unsigned check(const Book& b) {
    unsigned h=2166136261u;
    const auto p=reinterpret_cast<const uint8_t*>(&b);
    for (size_t i=0;i<offsetof(Book,check);++i) h=(h^p[i])*16777619u;
    return h;
}
void save() {
    if (!dirty) return;
    book.check=check(book);
    if (!path.empty() && !kept::write(path,&book,sizeof book)) { retry=150; return; }
    dirty=false;
}
void read() {
    if (dirty) return;
    book={}; path.clear();
    if (cfg_testing()) return;
    wchar_t root[MAX_PATH];
    DWORD size=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!size || size>=MAX_PATH-40) return;
    path=std::wstring(root)+L"\\TRR";
    if (!CreateDirectoryW(path.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) { path.clear(); return; }
    path+=L"\\Kingsmere-crossings.bin";
    std::vector<uint8_t> bytes;
    int was=0;
    auto result=kept::read(path,bytes,sizeof(Book)*2,[](const std::vector<uint8_t>& data){
        if (data.size()>sizeof(Book)) return kept::Later;
        if (data.size()!=sizeof(Book)) return kept::Broken;
        Book b;
        std::memcpy(&b,data.data(),sizeof b);
        if (b.magic!=book.magic) return kept::Later;
        return b.count<=capacity && b.check==check(b) ? kept::Whole : kept::Broken;
    },&was);
    if (result==kept::NotOurs) path.clear();
    if (result==kept::Good) {
        std::memcpy(&book,bytes.data(),sizeof book);
        dirty=was==1;
    }
}
const Words& title(int i) { return trail.words[trail.gap[i].text]; }
float sq(float x) { return x*x; }
float distance2(Zone a,Zone b) { return sq(a.x-b.x)+sq(a.y-b.y)+sq(a.z-b.z); }
// Earliest contact on a control step, including a fast pass through a small zone.
bool touch(Zone a,Zone b,Zone q,float& at) {
    const float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    const float d=sq(x)+sq(y)+sq(z);
    if (distance2({a.x+at*x,a.y+at*y,a.z+at*z,0},q)<=sq(q.r)) return true;
    const float u=(q.x-a.x)*x+(q.y-a.y)*y+(q.z-a.z)*z;
    const float disc=u*u-d*(distance2(q,a)-sq(q.r));
    if (d<.0001f || disc<0) return false;
    float enter=(u-std::sqrt(disc))/d;
    if (enter<at || enter>1) return false;
    at=enter;
    return true;
}
void finish(int i,Zone p) {
    auto& f=trail;
    f.run[i].found=true;
    feelsound::found(f.gap[i].zones>=5 || f.gap[i].seconds>=40); // JOY sound
    if (book.count<capacity) {
        std::memcpy(book.names[book.count++],f.gap[i].name,20);
        dirty=true; save();
    }
    f.queue[f.end++]=i;
    pause::glad(); // JOY pause
    f.finish=p; f.watch=12; f.speaker=-1;
}
void advance(Zone p,bool ground) {
    auto& f=trail;
    const bool cut=!f.live || distance2(p,f.last)>sq(780);
    Zone from=cut?p:f.last;
    for (int i=0;i<f.count;++i) {
        Run& r=f.run[i];
        if (r.found) continue;
        const Gap& g=f.gap[i];
        if (g.flags&2) continue; // JOY boat
        const Zone* z=f.zone+g.first;
        if (cut || ((g.flags&1) && ground)) r.next=0;
        if ((g.flags&1) && ground) continue;
        if (r.next && g.seconds>0 && ++r.ticks>g.seconds*30+.001f) r.next=0;
        float at=0;
        if (!r.next || (r.next==1 && distance2(p,z[0])<=sq(z[0].r))) {
            if (!touch(from,p,z[0],at)) continue;
            r.next=1; r.ticks=0;
        }
        while (r.next<g.zones && touch(from,p,z[r.next],at)) ++r.next;
        if (r.next==g.zones) finish(i,p);
    }
    f.last=p; f.live=true;
}
constexpr const wchar_t* districts[2][5]={
    {L"Old town",L"Docks",L"Central",L"Estate",L"Sea front"},
    {L"\uad6c\uc2dc\uac00\uc9c0",L"\ubd80\ub450",L"\uc911\uc559\uc5ed",L"\uc8fc\ud0dd \ub2e8\uc9c0",L"\ubc14\ub2f7\uac00"}
};
constexpr const wchar_t* reactions[2][5]={
    {L"Well, that saves the stairs.",L"Dry shoes, too.",L"You'll make the train.",L"Mind the washing!",L"Ten for the landing."},
    {L"\uacc4\ub2e8\uc740 \uad1c\ud788 \ub1a8\ub124.",L"\uc2e0\ubc1c\ub3c4 \uc548 \uc816\uc5c8\ub124.",L"\uae30\ucc28 \ud0c0\uc2dc\uaca0\uc5b4\uc694.",L"\ube68\ub798 \uc870\uc2ec\ud574\uc694!",L"\ucc29\uc9c0\ub294 \ub9cc\uc810\uc774\ub124\uc694."}
};
int pages(int q) {
    int n=0;
    for (int i=0;i<trail.count;++i) if (int(title(i).quarter)==q) ++n;
    return (n+11)/12;
}
void notebook(bool ko) {
    int q=0,j=trail.page;
    while (q<5 && j>=pages(q)) { j-=pages(q); ++q; }
    if (q==5) return;
    sheet.title=districts[ko][q];
    sheet.under=ko?L"\uc218\ucca9   /   \uc9c0\ub984\uae38":L"Notebook   /   Short cuts";
    if (q==4 && keep::book.roofsTicks>0) { // DAGGER roofs
        wchar_t dragonTime[80];
        int s=keep::book.roofsTicks/30;
        swprintf_s(dragonTime,ko?L"\uc6a9   %d:%02d   \uc9c0\uba74 \ucc29\uc9c0 %d\ud68c":L"Dragon   %d:%02d   Ground touches %d",
                   s/60,s%60,keep::book.roofsGround);
        sheet.under=dragonTime;
    }
    int row=0,skip=12*j;
    for (int i=0;i<trail.count && row<12;++i) {
        const auto& w=title(i);
        if (int(w.quarter)!=q) continue;
        if (skip>0) { --skip; continue; }
        auto& r=sheet.rows[row++];
        r.off=!trail.run[i].found;
        r.text=r.off?L"\u2014":ko?w.ko:w.en;
    }
    while (row<12) { auto& r=sheet.rows[row++]; r.off=true; r.text=L" "; }
    sheet.keys[0].second=ko?L"\uae38\uac8c \ub20c\ub7ec \ub2e4\uc74c \uc7a5":L"Hold for next page";
}
}
void boat_jump(const char* name,float x,float y,float z) { // JOY boat
    for (int i=0;i<trail.count;++i)
        if (!trail.run[i].found && !std::strcmp(name,trail.gap[i].name)) finish(i,{x,y,z,0});
}
void page() {
    int n=0;
    for (int q=0;q<5;++q) n+=pages(q);
    if (!n) return;
    trail.page=(trail.page+1)%n;
    trail.reading=225;
    trail.desk=trail.last;
}
void leave() {
    save();
    trail.live=false; trail.reading=trail.watch=trail.spoken=trail.showing=0;
    trail.begin=trail.end; trail.speaker=-1;
}
void open(const File& file) {
    leave();
    trail={};
    size_t n,m,w;
    auto g=file.get<Gap>("GAPS",n);
    auto z=file.get<Zone>("TPTS",m);
    auto words=file.get<Words>("GWRD",w);
    if (!g || !n || !z || !words || n>capacity) return;
    for (size_t i=0;i<n;++i) {
        const auto& a=g[i];
        if (!a.name[0] || !std::memchr(a.name,0,20) || a.text>=w || a.zones<2 || size_t(a.first)+a.zones>m ||
            !std::isfinite(a.seconds) || a.seconds<0) return;
        const auto& b=words[a.text];
        if (b.quarter>=5 || b.en[63] || b.ko[63]) return;
        for (size_t j=a.first;j<size_t(a.first)+a.zones;++j) {
            auto& p=z[j];
            if (!(p.r>0 && p.r<1e6f) || !std::isfinite(p.x+p.y+p.z)) return;
        }
    }
    read();
    trail.gap=g; trail.zone=z; trail.words=words; trail.count=int(n);
    for (int i=0;i<int(n);++i) for (unsigned j=0;j<book.count;++j)
        if (!std::strncmp(book.names[j],g[i].name,20)) trail.run[i].found=true;
    sheet.rows.resize(12);
    for (auto& row:sheet.rows) row.text.reserve(64);
    sheet.keys.resize(1); sheet.keys[0].first=L"{use}";
    line.words.reserve(64); line.who.reserve(24);
}
void notice(uint32_t who,float x,float y,float z,PersonState& wants) {
    auto& f=trail;
    if (!f.watch || f.speaker>=0 || (wants.act!=ActStand && wants.act!=ActWait)) return;
    const auto& p=f.finish;
    if (sq(x-p.x)+sq(z-p.z)>sq(3900) || std::fabs(y-p.y)>6100) return;
    const float eye[]={x,y+630,z},there[]={p.x,p.y+510,p.z};
    if (cityphys::ray(eye,there,cityphys::SEE_FIXED).hit) return;
    wants.flags|=PersonLooks;
    std::copy_n(there,3,wants.look);
    wants.act=ActLookUp;
    f.speaker=int(who);
}
void step(const float at[3],float paving,bool standing,bool away,bool quiet,bool ko) {
    auto& f=trail;
    if (!f.count) return;
    if (dirty && --retry<=0) save();
    if (away) { f.live=false; f.watch=f.reading=0;
        if (f.begin==f.end || !(f.gap[f.queue[f.begin]].flags&2)) return; // JOY boat
    }
    if (f.watch) --f.watch;
    const Zone p={at[0],at[1],at[2],0};
    if (!away) advance(p,standing && std::fabs(at[1]-paving)<=125);
    if (f.reading && distance2(p,f.desk)>sq(760)) f.reading=0;
    if (f.reading) {
        if (f.reading==225) notebook(ko);
        --f.reading;
        hud::panel(&sheet);
    }
    if (quiet || f.begin==f.end) return;
    const int i=f.queue[f.begin];
    const Words& w=title(i);
    if (f.showing<76) {
        line.who.clear();
        line.words=ko?w.ko:w.en;
        hud::say(hud::Room,line);
        ++f.showing;
    } else if (f.speaker>=0 && f.begin+1==f.end && f.spoken<88) {
        line.who=ko?L"\uae38\uac00\uc5d0\uc11c":L"From the street";
        line.words=reactions[ko][w.quarter];
        hud::say(hud::Room,line);
        ++f.spoken;
    } else { ++f.begin; f.showing=f.spoken=0; }
}
} } }
