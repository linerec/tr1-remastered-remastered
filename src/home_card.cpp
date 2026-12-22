// Called from the run export, never from DllMain.
#include "common.h"
#include "selfbuild.h"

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
}
extern "C" void trr_build_home() {
    if (!trmod::g_base) return;
    std::string message;
    const auto result=trmod::homebuild::run(trmod::cfg_dir(),progress,message);
    if (card) { DestroyWindow(card); card=nullptr; }
    if (result!=trmod::homebuild::Result::absent)
        trmod::log("selfbuild: %s%s",result==trmod::homebuild::Result::failed ? "failed: " : "",message.c_str());
}
