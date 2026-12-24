// Called from the run export, never from DllMain.
#include "common.h"
#include "selfbuild.h"
#include <string>

namespace {
HWND card;
// Letters to be read from a sofa: 24 of the game window's 1080 lines (docs/SCREEN.md); both boxes grow with them.
float scale(const RECT& r) { const float k = float(r.bottom - r.top) / 1080; return k < .8f ? .8f : k; }
void letters(HWND w, float k) {
    static HFONT font = CreateFontW(-int(24 * k + .5f), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                                    PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN ? L"Malgun Gothic" : L"Segoe UI");
    SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(font), 0);
}
void progress(unsigned done, unsigned total) {
    if (!card) {
        HWND owner=trmod::game_window();
        RECT r{};
        if (!owner || !GetWindowRect(owner,&r)) return;
        const float k=scale(r);
        const int wide=int(820*k),high=int(84*k);
        card=CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"",
            WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
            (r.left+r.right-wide)/2,(r.top+r.bottom-high)/2,wide,high,
            owner,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!card) return;
        letters(card,k);
        ShowWindow(card,SW_SHOWNOACTIVATE);
        trmod::log("selfbuild: progress card shown");
    }
    wchar_t label[180];
    const bool ko=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_KOREAN;
    swprintf_s(label, ko ?
        L"\uac8c\uc784 \ud30c\uc77c\ub85c \ub77c\ub77c\uc758 \uc9d1\uc744 \ub9cc\ub4dc\ub294 \uc911 (\ud55c \ubc88\ub9cc)   %u / %u" :
        L"Building Lara's Home from your game files (once)   %u / %u",done+1,total);
    SetWindowTextW(card,label);
    UpdateWindow(card);
}
// The build was refused: say so on the title screen, with what to do. A click or half a minute closes it.
LRESULT CALLBACK notice_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_LBUTTONDOWN || (m == WM_TIMER && wp == 1)) {
        DestroyWindow(w);
        return 0;
    }
    if (m == WM_NCHITTEST) return HTCLIENT;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return CallWindowProcW(reinterpret_cast<WNDPROC>(GetPropW(w, L"trr")), w, m, wp, lp);
}
void notice(const std::string& why) {
    HWND owner = trmod::game_window();
    RECT r{};
    if (!owner || !GetWindowRect(owner, &r)) return;
    const bool ko = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN;
    // The builder's own words, see selfbuild.cpp. Paths are ASCII: the recipe allows nothing else.
    auto after = [&](const char* start) -> std::wstring {
        if (why.rfind(start, 0) != 0) return {};
        std::wstring s(why.begin() + strlen(start), why.end());
        for (wchar_t& c : s) if (c == L'/') c = L'\\';
        return s;
    };
    const wchar_t* text = ko ? L"\uc790\uc138\ud55c \uc774\uc720\ub294 1\\trr.log\uc758 selfbuild \uc904\uc5d0 \uc788\uc2b5\ub2c8\ub2e4."
              : L"The line \"selfbuild\" in 1\\trr.log says why.";
    std::wstring file;
    const bool films = why.find("trr_films/") != std::string::npos, city = why.find("trr_city/") != std::string::npos;
    if (films)
        text = ko ? L"1\\trr_films \ud3f4\ub354\uc5d0 \uc788\uc5b4\uc57c \ud560 \uc0b0 \uc785\uad6c \ud30c\uc77c\uc774 \uc5c6\uac70\ub098 \ub2e4\ub978 \ubc84\uc804\uc785\ub2c8\ub2e4.\n\ub0b4\ub824\ubc1b\uc740 \ub77c\ub77c\uc758 \uc9d1 \uc555\ucd95 \ud30c\uc77c\uc758 trr_films \ud3f4\ub354\ub97c \ub2e4\uc2dc \ub123\uc5b4 \uc8fc\uc138\uc694."
              : L"The entrance on the hill, in 1\\trr_films, is missing or of another version.\nCopy the trr_films folder from the download of Lara's Home again.";
    else if (city)
        text = ko ? L"1\\trr_city \ud3f4\ub354\uc758 \ud30c\uc77c\uc774 \uc5c6\uac70\ub098 \ub2e4\ub978 \ubc84\uc804\uc785\ub2c8\ub2e4.\n\ub0b4\ub824\ubc1b\uc740 \uc555\ucd95 \ud30c\uc77c\uc758 trr_city \ud3f4\ub354\ub97c \ud1b5\uc9f8\ub85c \ub2e4\uc2dc \ub123\uc5b4 \uc8fc\uc138\uc694."
              : L"A file in 1\\trr_city is missing or of another version.\nCopy the whole trr_city folder from the download again.";
    else if (why.find("alloc") != std::string::npos)
        text = ko ? L"\ub0a8\uc740 \uba54\ubaa8\ub9ac\uac00 \ubaa8\uc790\ub78d\ub2c8\ub2e4.\n\ub2e4\ub978 \ud504\ub85c\uadf8\ub7a8\uc744 \ub2eb\uace0 \uac8c\uc784\uc744 \ub2e4\uc2dc \uc2dc\uc791\ud574 \uc8fc\uc138\uc694."
              : L"There was not enough free memory.\nClose other programs and start the game again.";
    else if (!(file = after("need original Steam 25209630: ")).empty())
        text = ko ? L"\ub2e4\ub978 \ubaa8\ub4dc\ub098 \uc608\uc804 TRR\uc774 \ubc14\uafbc \uac8c\uc784 \ud30c\uc77c: %ls\n\uc2a4\ud300 > \uc18d\uc131 > \uc124\uce58\ub41c \ud30c\uc77c > \ubb34\uacb0\uc131 \uac80\uc0ac\ub85c \ub418\ub3cc\ub9b0 \ub4a4 TRR\uc758 tomb1.dll\uc744 \ub2e4\uc2dc \ub123\uc5b4 \uc8fc\uc138\uc694."
              : L"This game file was changed by another mod or an older TRR: %ls\nIn Steam: Properties > Installed Files > Verify integrity. Then copy TRR's tomb1.dll in again.";
    else if (!(file = after("preserving unknown file: ")).empty()) {
        file = L"1\\" + file;
        text = ko ? L"TRR\uc774 \ubaa8\ub974\ub294 \ud30c\uc77c: %ls\n\ub2e4\ub978 \uacf3\uc73c\ub85c \uc62e\uae34 \ub4a4 \ub2e4\uc2dc \uc2dc\uc791\ud574 \uc8fc\uc138\uc694."
              : L"TRR does not know this file: %ls\nMove it somewhere else and start the game again.";
    } else if (!after("SHA-256 mismatch: 0/").empty() || !after("missing ").empty())
        text = ko ? L"1\\trr_home \ud3f4\ub354\uc758 \ud30c\uc77c\uc774 \uc5c6\uac70\ub098 \uc190\uc0c1\ub418\uc5c8\uc2b5\ub2c8\ub2e4.\n\ub0b4\ub824\ubc1b\uc740 \uc555\ucd95 \ud30c\uc77c\uc758 trr_home \ud3f4\ub354\ub97c \ud1b5\uc9f8\ub85c \ub2e4\uc2dc \ub123\uc5b4 \uc8fc\uc138\uc694."
              : L"A file in 1\\trr_home is missing or damaged.\nCopy the whole trr_home folder from the download again.";
    else if (!(file = after("SHA-256 mismatch: ")).empty())
        text = ko ? L"\ub2e4\ub978 \ubaa8\ub4dc\ub098 \uc608\uc804 TRR\uc774 \ubc14\uafbc \uac8c\uc784 \ud30c\uc77c: %ls\n\uc2a4\ud300 > \uc18d\uc131 > \uc124\uce58\ub41c \ud30c\uc77c > \ubb34\uacb0\uc131 \uac80\uc0ac\ub85c \ub418\ub3cc\ub9b0 \ub4a4 TRR\uc758 tomb1.dll\uc744 \ub2e4\uc2dc \ub123\uc5b4 \uc8fc\uc138\uc694."
              : L"This game file was changed by another mod or an older TRR: %ls\nIn Steam: Properties > Installed Files > Verify integrity. Then copy TRR's tomb1.dll in again.";
    wchar_t line[400], label[640];
#pragma warning(suppress : 4774)
    swprintf_s(line, text, file.c_str());
    swprintf_s(label, L"%ls\n\n%ls", ko ? L"\ub77c\ub77c\uc758 \uc9d1\uc744 \ub9cc\ub4e4\uc9c0 \ubabb\ud574 \uac8c\uc784 \uc6d0\ub798\uc758 \uc9d1\uc73c\ub85c \uc2dc\uc791\ud569\ub2c8\ub2e4."
              : L"TRR could not build its Lara's Home. The game's own Home is used.", line);
    const float k = scale(r);
    const int wide = int(1240 * k), high = int(210 * k);
    HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", label, WS_POPUP | WS_BORDER | SS_CENTER | SS_NOPREFIX,
        (r.left + r.right - wide) / 2, r.top + (r.bottom - r.top) / 12, wide, high,
        owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!w) return;
    letters(w, k);
    SetPropW(w, L"trr", reinterpret_cast<HANDLE>(GetWindowLongPtrW(w, GWLP_WNDPROC)));
    SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&notice_proc));
    SetTimer(w, 1, 30000, nullptr);
    ShowWindow(w, SW_SHOWNOACTIVATE);
    UpdateWindow(w);
}
}
extern "C" void trr_build_home() {
    if (!trmod::g_base) return;
    std::string message;
    const auto result=trmod::homebuild::run(trmod::cfg_dir(),progress,message);
    if (card) { DestroyWindow(card); card=nullptr; }
    if (result!=trmod::homebuild::Result::absent)
        trmod::log("selfbuild: %s%s",result==trmod::homebuild::Result::failed ? "failed: " : "",message.c_str());
    if (result==trmod::homebuild::Result::failed) notice(message);
}
