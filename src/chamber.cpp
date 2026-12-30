#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "chamber.h"
#include "common.h"
#include "city_rooms_play.h"
#include "keys.h"
#include <algorithm>
#include <windows.h>
#include <Xinput.h>

namespace trmod::chamber {
const Line lines[]={
#include "chamber_lines.inl"
};
namespace {
bool gamepad(XINPUT_GAMEPAD& pad) {
    using Get=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    static const Get get=[]()->Get {
        for (auto dll:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}) {
            auto m=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (m) return reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(m,"XInputGetState")));
        }
        return nullptr;
    }();
    static int slot=-1, wait=0;
    if (!get || !game_focused()) return false;
    XINPUT_STATE state{};
    if (slot>=0 && !get(slot,&state)) { pad=state.Gamepad; return true; }
    slot=-1;
    if (wait-->0) return false;
    wait=60;
    for (int i=0;i<4;++i) if (!get(i,&state)) {
        pad=state.Gamepad; slot=i; return true;
    }
    return false;
}

// The room owns two changing pictures. Rasterise only when the chalk changes.
struct Board {
    static constexpr int w=768,h=576;
    HDC dc=nullptr;
    HBITMAP surface=nullptr;
    HGDIOBJ old=nullptr;
    HFONT fonts[4]={};
    uint32_t* pixels=nullptr;
    std::vector<uint32_t> rgba;
    uint64_t stamp=0;
    Board() {
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        dc=CreateCompatibleDC(nullptr);
        surface=CreateDIBSection(dc,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
        if (!dc || !surface) return;
        old=SelectObject(dc,surface);
        SetBkMode(dc,TRANSPARENT);
        int sizes[]={39,56,80,147};
        for (int i=0;i<4;++i) fonts[i]=CreateFontW(-sizes[i],0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Malgun Gothic");
        rgba.resize(w*h);
    }
    ~Board() {
        if (old) SelectObject(dc,old);
        if (dc) DeleteDC(dc);
        if (surface) DeleteObject(surface);
        for (auto f:fonts) if (f) DeleteObject(f);
    }
    void fill(uint32_t col) { std::fill(pixels,pixels+w*h,col); }
    void write(const wchar_t* word,int y,int size,COLORREF col=RGB(242,235,203)) {
        RECT box{12,y,w-12,y+160};
        SelectObject(dc,fonts[size]);
        SetTextColor(dc,col);
        DrawTextW(dc,word,-1,&box,DT_CENTER|DT_SINGLELINE|DT_NOPREFIX);
    }
    void finish(uint64_t id) {
        GdiFlush();
        unsigned seed=1986;
        for (int i=0;i<w*h;++i) {
            seed=seed*1664525u+1013904223u;
            const uint32_t p=pixels[i];
            rgba[i]=(0xff000000u | ((p&255)<<16) | (p&0xff00) | ((p>>16)&255))-(seed>>28)*0x010101;
        }
        stamp=id;
    }
};
}
Input controls(bool& leave) {
    Input k;
    bool live=!cfg_testing() && game_focused();
    bool l=(keysDown&0x404)!=0 || axis< -48 || (live && keys::down(keys::Left));
    bool r=(keysDown&0x808)!=0 || axis>48 || (live && keys::down(keys::Right));
    float opening=(keysDown&1) || (live && keys::down(keys::Up)) ? 1.f : .65f;
    k.action=(keysDown&0x2000040)!=0 || (live && (keys::down(keys::Use) || (GetAsyncKeyState('E')&0x8000)));
    leave=(keysDown&4096)!=0 || (live && keys::down(keys::Back));
    XINPUT_GAMEPAD pad{};
    if (live && gamepad(pad)) {
        const auto pressure=[](BYTE trigger,SHORT stick) {
            return std::clamp((std::max(trigger/255.f,stick/32767.f)-.11f)/.89f,0.f,1.f);
        };
        k.supply=pressure(pad.bRightTrigger,pad.sThumbRY);
        k.vent=pressure(pad.bLeftTrigger,pad.sThumbLY);
        leave|=(pad.wButtons&XINPUT_GAMEPAD_B)!=0;
    }
    if (l) k.vent=std::max(k.vent,opening);
    if (r) k.supply=std::max(k.supply,opening);
    k.side=int(r)-int(l);
    return k;
}
int slate(const Run& r,bool active,bool korean,bool waiting) {
    static Board b;
    if (b.rgba.empty()) return -1;
    auto word=[&](const wchar_t* en,const wchar_t* ko){return korean ? ko : en;};
    const int taps=r.taps, goal=int(r.goal());
    const uint64_t id=1+r.phase+8*(r.detail+4*(r.choice+3*(goal+21*(taps+6*(korean+2*active+
        4*(r.slow>=300)+8*(r.ears>0)+16*waiting+32*r.dummy+64*(r.settled>0)+128*(r.gap>0))))));
    if (b.stamp!=id) {
        b.fill(0x223735);
        wchar_t text[80];
        if (!active) {
            b.write(word(L"LOWE",L"\ub85c\uc758 \uc7a0\uc218 \ud559\uad50"),77,2);
            b.write(L"18   /   9   /   0 m",208,2);
            b.write(word(L"1   \u2022   4   \u2022   4",L"1   \u2022   4   \u2022   4"),372,2);
        } else if (r.phase==Ask) {
            b.write(word(L"Ask Will",L"\uc70c\uc5d0\uac8c \ubb3b\uae30"),16,2);
            for (int i=0;i<3;++i) {
                auto& line=lines[6*r.detail+i*2];
                if (korean) swprintf_s(text,L"%ls%ls",i==r.choice?L">  ":L"",line.korean);
                else swprintf_s(text,L"%ls%hs",i==r.choice?L">  ":L"",line.english);
                b.write(text,154+i*97,0,i==r.choice?RGB(255,221,116):RGB(203,205,195));
            }
            b.write(word(L"\u2190  \u2192     Ask",L"\u2190  \u2192     \uc9c8\ubb38"),464,1);
        } else {
            swprintf_s(text,L"%d m",goal);
            b.write(text,8,3);
            if (r.phase==Signal) {
                b.write(r.stop ? word(L"Four \u2022 Up",L"\ub124 \ubc88 \u2022 \uc62c\ub824 \uc918\uc694") : word(L"One \u2022 Here",L"\ud55c \ubc88 \u2022 \uc5ec\uae30 \uc788\uc5b4\uc694"),189,2);
                swprintf_s(text,L"%ls   %d / %d",word(L"Knock",L"\ub450\ub4dc\ub9ac\uae30"),taps,r.count());
                b.write(text,322,1);
            } else {
                auto note=r.phase==Ease ? word(L"Down, then hold",L"\ub2e4\uc2dc \ub0b4\ub824\uc11c \uc720\uc9c0") :
                    r.ears ? word(L"His ears!",L"\uadc0\uac00 \uc544\ud30c\uc694!") :
                    r.slow>=300 ? word(L"Keep moving",L"\uacc4\uc18d \ub3cc\ub824\uc694") :
                    r.settled || r.phase==Reply || waiting ? word(L"Hold",L"\uc720\uc9c0") :
                    r.dummy ? word(L"Drill",L"\ud6c8\ub828") : word(L"Steady",L"\ucc9c\ucc9c\ud788");
                b.write(note,207,2);
                b.write(word(L"\u2190 Vent     Air \u2192",L"\u2190 \ubc30\uae30     \uae09\uae30 \u2192"),350,2);
            }
            b.write(word(L"Back \u2022 Stand",L"\ub4a4\ub85c \u2022 \uc77c\uc5b4\ub098\uae30"),488,0);
        }
        b.finish(id);
    }
    return city::play::canvas("low_slate",b.w,b.h,b.rgba,id);
}
int logbook(int best,int last,int drills,bool korean) {
    static Board b;
    if (b.rgba.empty()) return -1;
    uint64_t id=1+((uint64_t(best)*90000001+last)*2+korean)*100000+drills;
    if (b.stamp!=id) {
        b.fill(0xe5d2a0);
        const COLORREF ink=RGB(49,54,57);
        b.write(korean ? L"\ud6c8\ub828 \uae30\ub85d\ubd80" : L"DRILL LOG",26,2,ink);
        wchar_t row[64];
        swprintf_s(row,L"1986   /   No. %05d",drills);
        b.write(row,143,1,ink);
        int i=0;
        for (int n:{best,last}) {
            const wchar_t* title=i ? (korean ? L"\ucd5c\uadfc" : L"Last") : (korean ? L"\ucd5c\uace0" : L"Best");
            swprintf_s(row,L"%ls     %02d:%02d.%d",title,n/1800,n/30%60,n/3%10);
            b.write(row,252+134*i++,2,ink);
        }
        b.finish(id);
    }
    return city::play::canvas("low_log",b.w,b.h,b.rgba,id);
}
}
