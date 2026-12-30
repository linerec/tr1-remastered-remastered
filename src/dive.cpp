#include "tide_bay.h" // JOY tide
#include "dive.h"
#include "dive_swim.h"
#include "dive_book.h"
#include "dive_bed.h"
#include "city_gl.h"
#include "city_sound.h"
#include "common.h"
#include "game_tr1.h"
#include "rig.h"
#include "torch.h"
#include <mutex>

namespace trmod {
void quest_note(const std::wstring&);
namespace dive {
namespace {
constexpr float dx=180*1024, dz=488*1024, bx=436.55f*1024, bz=75.45f*1024;
struct Scene {
    Dive dive;
    Book book;
    P here{99,0,0};
    bool offered=false, later=false;
} front;
std::mutex gate;
Dive g;
Logbook journal;
P here{};
bool lastOffer=false, diving=false, nearBoard=false, nearby=false, started=false, warned=false;
int full=1800, retry=0;
int16_t& breath() { return *reinterpret_cast<int16_t*>(tr1::lara_info()+tr1::INFO_AIR); }
bool offered() { return (rig::is(rig::Lost)||rig::visiting(rig::Lost)) && !rig::has(rig::Bag); }
bool later() { return rig::is(rig::Told) || (rig::has(rig::Bag) && !rig::visiting(rig::Lost)); }
void warning() {
    if (warned || cfg_testing()) return;
    warned=true;
    quest_note(quest_in_korean() ? L"\uc7a0\uc218 \uae30\ub85d \ud30c\uc77c\uc744 \ud655\uc778\ud558\uc138\uc694. \uc774\ubc88 \uae30\ub85d\uc740 \uc800\uc7a5\ub418\uc9c0 \uc54a\uc744 \uc218 \uc788\uc2b5\ub2c8\ub2e4." :
                                 L"Check the dive log. This dive may not be saved.");
}
void save() {
    if (cfg_testing() || (rig::visiting(rig::Lost) && !rig::is(rig::Lost))) return;
    if (!journal.save()) { warning(); retry=150; }
}
void load() {
    started=true;
    if (cfg_testing()) return;
    wchar_t root[MAX_PATH];
    const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!n || n>MAX_PATH-40) { warning(); return; }
    const std::wstring dir=std::wstring(root)+L"\\TRR";
    if (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) { warning(); return; }
    if (!journal.load(dir+L"\\Kingsmere-dives.bin")) warning();
}
void sound(const char* name,P at) {
    const P q=city_at(at);
    const float p[]={q.x,q.y,q.z};
    citysound::play(name,p,.6f,1);
}
const wchar_t* action(bool pressed,bool ko) {
    if (!nearby || !tr1::lara_item() || *reinterpret_cast<int16_t*>(tr1::lara_item()+tr1::ITEM_HITPOINTS)<=0) return nullptr;
    static wchar_t line[144];
    Book& b=journal.book;
    if (nearBoard) {
        int count=0;
        for (auto mask=b.tags;mask;mask>>=1) count+=mask&1;
        if (!b.depth) return ko ? L"\ubb34\ub3c4\ud68c\uc7a5 1901-1953   \ubb3c\uc0b4\uc774 \uba4e\uc744 \ub54c \uc8fc\ud669\uc0c9 \ubd80\ud45c \uc544\ub798\ub85c" :
                                  L"Ballroom 1901-1953   Dive at slack water under the orange buoy";
        swprintf_s(line,ko ? L"\ucd5c\uace0 \uc7a0\uc218  %.1f m   %02u:%02u   \uc637\ud45c %d/9" : L"Best dive  %.1f m   %02u:%02u   Cloakroom checks %d/9",
                   b.depth*.1,b.ticks/1800,b.ticks/30%60,count);
        return line;
    }
    if (!diving) return nullptr;
    const Act a=g.near_at(here,offered(),later()?b.tags:511);
    if (pressed && a!=None && a!=Look) {
        g.use(a,breath(),full);
        if (a==Take) {
            rig::happened(rig::Bag);
            sound("dive_bag",bag);
            quest_note(ko ? L"\ub0a9\ud488\uc11c   \ud638\ud761\uc6a9 \uac00\uc2a4 40\ubcd1, \ube75 30\ub369\uc774, \uc6b0\ud3b8 \uc790\ub8e8 \ud558\ub098. \uc2dc\ud50c\ub9ac \ubd80\ub450, \uc544\ud649 \ubc24\ub9c8\ub2e4." :
                            L"DELIVERY   40 gas bottles, 30 loaves, 1 sack of post. Shipley Wharf, every ninth night.");
        }
        if (a==Find) {
            b.tags|=1u<<g.which;
            save();
            sound("dive_check",here);
        }
        if (a==Lift) sound("dive_bar",bar);
        if (a==Open) sound("dive_hatch",hatch);
        if (a==Breath && g.cooldown[g.which]) sound("dive_breath",here);
        return L"";
    }
    switch (a) {
    case Lift:return ko ? L"{use} \uc591\uc190\uc73c\ub85c \ube57\uc7a5 \ub4e4\uae30" : L"{use} Lift the bar with both hands";
    case Open:return ko ? L"{use} \uc810\uac80\uad6c \uc5f4\uae30" : L"{use} Open the inspection hatch";
    case Look:return ko ? L"\uc190\uc804\ub4f1\uc73c\ub85c \uc774\uc74c\uc0c8\ub97c \ube44\ucd94\uc138\uc694" : L"Shine the torch along the seam";
    case Take:return ko ? L"{use} \uc70c\uc758 \uac00\ubc29 \ucc59\uae30\uae30" : L"{use} Take Will's bag";
    case Breath:return ko ? L"{use} \uc228 \ud55c \ubc88 \ub4e4\uc774\uc26c\uae30" : L"{use} Take one breath";
    case Find:return ko ? L"{use} \uc637\ud45c \uc90d\uae30" : L"{use} Pick up a cloakroom check";
    default:return nullptr;
    }
}
void test(const char* word) {
    if (!cfg_testing()) return;
    if (!strcmp(word,"reset")) { g={}; journal.book={}; }
    if (!strcmp(word,"mirror")) { g.past=true;g.mirror=150; }
    if (!strcmp(word,"bar")) g.lift=1;
    if (!strcmp(word,"door")) g.lift=72;
    if (!strcmp(word,"lit")) g.found=true;
    if (!strcmp(word,"hatch")) { g.found=true; g.panel=30;g.lift=72; }
    if (!strcmp(word,"action")) action(true,false);
    if (!strcmp(word,"checks")) journal.book.tags=511;
    if (!strcmp(word,"bag")) { rig::test.fetch_or(rig::Lost); lastOffer=true; g.lift=72; g.panel=30; }
    if (!strcmp(word,"free")) { rig::happened(rig::Bag); g.skylight=30; }
    if (!strcmp(word,"pockets")) for (int& clock:g.cooldown) clock=0;
    if (!strcmp(word,"board")) journal.book.better(162,5010);
    if (!strcmp(word,"air")) breath()=550;
    log("dive: %.2f %.2f %.2f air %d bubbles %d %d %d mirror %d door %d lit %d hatch %d offered %d taken %d checks %u best %u/%u",
        here.x,here.y,here.z,breath(),g.cooldown[0],g.cooldown[1],g.cooldown[2],g.mirror,g.lift,g.found,g.panel,
        offered(),rig::has(rig::Bag),journal.book.tags,journal.book.depth,journal.book.ticks);
}
P point(float x,float y,float z) { return {x+dx,2560-y,z-dz}; }
}
void tick(uint8_t* it,float x,float y,float z,bool swim) {
    offer=action; inspect=test;
    if (journal.dirty && !rig::visiting(rig::Lost) && --retry<=0) save();
    auto* raw=reinterpret_cast<int32_t*>(it+tr1::ITEM_POS_X);
    P p=point(float(raw[0]),float(raw[1]),float(raw[2]));
    const bool range=fabsf(p.x-X)<32*metre && fabsf(p.z-Z)<28*metre;
    nearBoard=fabsf(p.y-477)<810 && hypotf(p.x-bx,p.z-bz)<1200;
    nearby=nearBoard || range;
    if (!nearby && !diving && !started) return;
    if (!started) {
        size_t bytes=0;
        const auto* data=static_cast<const uint32_t*>(city::section("DEEP",bytes));
        if (!data || bytes<rows*cols*32 || data[bytes/4-1]!=stamp) { nearby=false;return; }
        load();
    }
    // A new guest visit starts with a closed route. Never close a panel
    // around a swimmer who was already inside when the story changed.
    if (offered() && !lastOffer && !diving) {
        static_cast<Gates&>(g)={};
        g.past=false;
    }
    lastOffer=offered();
    g.step();
    if (swim && range) {
        diving=true;
        P prior=local(point(x,y,z));
        here=local(p);
        if (length(prior-here)<2 && fabsf(here.x)<17 && fabsf(here.z)<9 && fabsf(here.y)<7) {
            const P next=g.move(prior,here);
            if (length(next-here)>.0001f) {
                p=city_at(next); here=next;
                raw[0]=int(lroundf(p.x-dx)); raw[1]=int(lroundf(2560-p.y)); raw[2]=int(lroundf(p.z+dz));
            }
        }
        const auto beam=torch::read();
        g.approach(here,local(point(beam.source[0],beam.source[1],beam.source[2])),
                  {beam.way[0],-c*beam.way[1]+s*beam.way[2],s*beam.way[1]+c*beam.way[2]},torch::burning && beam.source[3]>0);
        if (later() && !offered() && !g.skylight) g.skylight=30;
        ++g.total;
        g.bestDepth=(std::max)(g.bestDepth,int(lroundf((tide::sea(p.x,p.z)-p.y)*10/metre)));
    } else {
        if (diving && p.y>=-2760 && range && g.bestDepth<=170 && !rig::visiting(rig::Lost) &&
            journal.book.better(g.bestDepth,g.total)) save();
        g.total=g.bestDepth=0;
        diving=false;
        here={99,0,0};
        if (nearby) full=(std::max)(full,int(breath()));
    }
    reflection=diving ? (std::min)(1.f,g.mirror/36.f) : 0.f;
    if (!nearby && !g.mirror && !g.cooldown[0] && !g.cooldown[1] && !g.cooldown[2] &&
        (!g.lift || g.lift==72) && (!g.panel || g.panel==30)) return;
    std::lock_guard<std::mutex> lock(gate);
    front={g,journal.book,here,offered(),later()};
}
#include "dive_draw.inl"
} }
