// Called from the run export, never from DllMain.
#include "common.h"
#include "selfbuild.h"
#include <string>

namespace {
HWND card;
void progress(unsigned done, unsigned total) {
    if (!card) {
        HWND owner=trmod::game_window();
        RECT r{};
        if (!owner || !GetWindowRect(owner,&r)) return;
        card=CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"",
            WS_POPUP | WS_BORDER | SS_CENTER | SS_CENTERIMAGE,
            (r.left+r.right)/2-210,(r.top+r.bottom)/2-30,420,60,
            owner,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!card) return;
        SendMessageW(card,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),0);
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
    if (!(file = after("need original Steam 25209630: ")).empty())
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
    HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", label, WS_POPUP | WS_BORDER | SS_CENTER | SS_NOPREFIX,
        (r.left + r.right) / 2 - 330, r.top + (r.bottom - r.top) / 12, 660, 104,
        owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!w) return;
    SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), 0);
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
