// The question at the start of the game, the progress and the result. Called from the run export (stubs.asm), never from
// DllMain; the game waits meanwhile, as it does while Lara's Home is built (home_card.cpp).
#define NOMINMAX
#include "common.h"
#include "kept_file.h"
#include "update_net.h"
#include <algorithm>
#include <memory>
#include <thread>

namespace trmod {
namespace update {
namespace {
enum Button { None, Yes = 101, Later, Skip };
bool korean() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN; }

class Window {
public:
    Window() {
        static bool once = false;
        WNDCLASSW c{};
        c.lpfnWndProc = &proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"TRR-update";
        c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
        c.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        if (!once) once = RegisterClassW(&c) != 0;
        const HWND owner = game_window();
        RECT r{};
        if (!owner || !GetWindowRect(owner, &r)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
        k_ = std::max(.8f, float(r.bottom - r.top) / 1080);                          // as home_card.cpp
        const int w = px(900), h = px(400);
        const bool quiet = cfg_testing();                                      // a test never takes the front
        w_ = CreateWindowExW(WS_EX_TOOLWINDOW | (quiet ? WS_EX_NOACTIVATE : 0), L"TRR-update", L"TRR", WS_POPUP | WS_BORDER | WS_CLIPCHILDREN,
                             (r.left + r.right - w) / 2, (r.top + r.bottom - h) / 2, w, h, owner, nullptr, c.hInstance, this);
        if (!w_) return;
        font_ = CreateFontW(-px(24), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, korean() ? L"Malgun Gothic" : L"Segoe UI");
        text_ = child(L"STATIC", L"", SS_NOPREFIX, 0, 30, 24, 840, 290);
        for (int i = 0; i < 3; ++i) b_[i] = child(L"BUTTON", L"", WS_TABSTOP | BS_PUSHBUTTON, Yes + i, 30 + i * 285, 326, 270, 48);
        ShowWindow(w_, quiet ? SW_SHOWNOACTIVATE : SW_SHOW);
    }
    ~Window() { if (w_) DestroyWindow(w_); if (font_) DeleteObject(font_); }
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    explicit operator bool() const { return w_ != nullptr; }

    void say(const std::wstring& text, const wchar_t* yes = nullptr, const wchar_t* later = nullptr, const wchar_t* skip = nullptr) {
        SetWindowTextW(text_, text.c_str());
        const wchar_t* const s[] = {yes, later, skip};
        for (int i = 0; i < 3; ++i) {
            if (s[i]) SetWindowTextW(b_[i], s[i]);
            ShowWindow(b_[i], s[i] ? SW_SHOWNA : SW_HIDE);
        }
        if (GetForegroundWindow() == w_) SetFocus(yes ? b_[0] : later ? b_[1] : w_);
        pressed_ = None;
    }
    // Until a button is pressed or `idle` (every 50 ms) returns true.
    Button wait(const std::function<bool()>& idle = {}) {
        while (pressed_ == None) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
            for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) {
                if (m.message == WM_QUIT) { PostQuitMessage(int(m.wParam)); return Later; }
                if (!IsDialogMessageW(w_, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
            }
            if (!IsWindow(w_)) { w_ = nullptr; return Later; }
            pad();
            if (idle && idle()) break;
        }
        const Button b = pressed_;
        pressed_ = None;
        return b;
    }

private:
    int px(int v) const { return int(float(v) * k_ + .5f); }
    HWND child(const wchar_t* cls, const wchar_t* label, DWORD style, int id, int x, int y, int w, int h) {
        const HWND c = CreateWindowExW(0, cls, label, WS_CHILD | (id ? 0 : WS_VISIBLE) | style, px(x), px(y), px(w), px(h), w_, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), 0);
        return c;
    }
    void press(int id) { if (id >= Yes && id <= Skip && IsWindowVisible(b_[id - Yes])) pressed_ = Button(id); }
    // A pad: A yes, B later, X skip.
    void pad() {
        struct State { DWORD n; WORD buttons; BYTE rest[10]; };
        using Get = DWORD(WINAPI*)(DWORD, State*);
        static const HMODULE dll = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        static const Get get = dll ? reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(dll, "XInputGetState"))) : nullptr;
        State s{};
        if (!get || get(0, &s) != ERROR_SUCCESS) return;
        const WORD now = WORD(s.buttons & ~pad_);
        pad_ = s.buttons;
        if (!game_focused()) return;
        if (now & 0x1000) press(Yes); else if (now & 0x2000) press(Later); else if (now & 0x4000) press(Skip);
    }
    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
        if (m == WM_NCCREATE) SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams));
        Window* const self = reinterpret_cast<Window*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (self && m == WM_COMMAND) {
            if (LOWORD(a) == IDCANCEL) self->press(Later);                           // Esc
            else if (LOWORD(a) == IDOK) { const HWND f = GetFocus(); self->press(GetParent(f) == w ? GetDlgCtrlID(f) : int(Yes)); }
            else if (HIWORD(a) == BN_CLICKED) self->press(LOWORD(a));
            return 0;
        }
        if (m == WM_CLOSE) { if (self) self->press(Later); return 0; }
        if (m == WM_CTLCOLORSTATIC) {
            SetTextColor(reinterpret_cast<HDC>(a), RGB(235, 230, 215));
            SetBkColor(reinterpret_cast<HDC>(a), RGB(0, 0, 0));
            return reinterpret_cast<LRESULT>(GetStockObject(BLACK_BRUSH));
        }
        return DefWindowProcW(w, m, a, b);
    }
    HWND w_ = nullptr, text_ = nullptr, b_[3] = {};
    HFONT font_ = nullptr;
    float k_ = 1;
    WORD pad_ = 0xFFFF;                                    // what is held when the window comes up does not count
    Button pressed_ = None;
};

struct Ask { std::string text, why; bool ok = false; HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr); };
std::shared_ptr<Ask> g_ask;                                // never freed while its thread runs
bool g_on = false, g_again = false;                        // g_again: this start follows an update

std::wstring w(const std::string& s) {
    std::wstring o(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), L'\0');
    if (!o.empty()) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], int(o.size()));
    return o;
}
std::wstring mb(uint64_t n) { return std::to_wstring((n + (1u << 20) - 1) >> 20) + L" MB"; }

// True: a new version is in place, and the game has to be started again. by_itself: no question, only what it does.
bool offer(const List& l, bool local, bool by_itself) {
    const std::wstring dir = cfg_dir(), v = w(l.version);
    const bool ko = korean();
    Window win;
    if (!win) return false;
    const Count c = since(dir, l, TRMOD_VERSION);
    const std::wstring counts = ko ? L"\ucd94\uac00 " + std::to_wstring(c.added) + L"\uac1c, \uc218\uc815 " + std::to_wstring(c.changed) + L"\uac1c, \uc0ad\uc81c " + std::to_wstring(c.removed) + L"\uac1c"
        : L"Files: " + std::to_wstring(c.added) + L" new, " + std::to_wstring(c.changed) + L" changed, " + std::to_wstring(c.removed) + L" removed";
    if (!by_itself) win.say((ko ? L"TRR " + v + L" \uc5c5\ub370\uc774\ud2b8\uac00 \uc788\uc2b5\ub2c8\ub2e4. \uc9c0\uae08 \ubc84\uc804\uc740 " TRMOD_VERSION_W L"\uc785\ub2c8\ub2e4." : L"TRR " + v + L" is out. You have " TRMOD_VERSION_W L".") +
            L"\n\n" + w(l.note) + L"\n\n" + counts + (ko ? L"\n\uc124\uc815\uacfc \uc138\uc774\ube0c\ub294 \uadf8\ub300\ub85c \ub0a8\uc2b5\ub2c8\ub2e4." : L"\nYour settings and saves stay as they are."),
            ko ? L"\uc5c5\ub370\uc774\ud2b8" : L"Update now", ko ? L"\ub098\uc911\uc5d0" : L"Later", ko ? L"\uc774 \ubc84\uc804 \uac74\ub108\ub6f0\uae30" : L"Skip this version");
    const wchar_t* const answer = cfg_testing() && cfg_int(L"update", L"answer", 0) ? L"yes" : nullptr;
    ULONGLONG t0 = GetTickCount64();
    Button b = by_itself ? Yes : win.wait([&] { return answer && GetTickCount64() - t0 > 2000; });
    if (answer) b = Yes;
    log("update: %s offered, answer %s", l.version.c_str(), b == Yes ? "yes" : b == Skip ? "skip" : "later");
    if (b == Skip) cfg_set_str(L"update", L"skip", v.c_str());
    if (b != Yes) return false;

    Progress p;
    Plan pl;
    std::string why;
    std::atomic<int> step{0};                              // 1 looks, 2 fetches, 3 puts in place, 4 done
    bool ok = false;
    std::thread work([&] {
        step = 1;
        try {
            ok = plan(dir, l, pl, p, why);
            if (ok) { step = 2; ok = stage(dir, l, pl, local ? Fetch{} : Fetch(&fetch_pack), p, why); }
            if (ok && p.stop) { ok = false; why = "stopped"; }
            if (ok) { step = 3; ok = apply(dir, l, pl, why); }
        } catch (const std::exception& e) { ok = false; why = e.what(); }
        step = 4;
    });
    const std::wstring head = L"TRR " TRMOD_VERSION_W L"  \u2192  " + v + L"\n" + w(l.note) + L"\n\n";
    const auto show = [&] {
        const int s = step;
        const uint64_t d = p.done, t = p.total;
        std::wstring line = s <= 1 ? (ko ? L"\uc9c0\uae08 \uc788\ub294 \ud30c\uc77c\uc744 \ud655\uc778\ud558\ub294 \uc911" : L"Checking your files")
                          : s == 2 ? (local ? (ko ? L"\uc0c8 \ud30c\uc77c\uc744 \uc900\ube44\ud558\ub294 \uc911" : L"Preparing the new files") : (ko ? L"\uc0c8 \ud30c\uc77c\uc744 \ubc1b\ub294 \uc911" : L"Downloading the new files"))
                                   : (ko ? L"\ud30c\uc77c\uc744 \ubc14\uafb8\ub294 \uc911\uc785\ub2c8\ub2e4. \uac8c\uc784\uc744 \ub044\uc9c0 \ub9c8\uc138\uc694." : L"Putting the files in place. Please do not close the game.");
        if (s < 3 && t) line += L"\n\n" + mb(d) + L" / " + mb(t) + L"   (" + std::to_wstring(std::min<uint64_t>(100, d * 100 / t)) + L"%)";
        win.say(head + line, nullptr, s < 3 ? (ko ? L"\ub098\uc911\uc5d0" : L"Not now") : nullptr);
    };
    show();
    ULONGLONG last = GetTickCount64();
    int shown = -1;
    while (step != 4) {
        const Button q = win.wait([&] { return step == 4 || step != shown || GetTickCount64() - last > 400; });
        if (q == Later && win) p.stop = true;
        if (step != 4) { last = GetTickCount64(); shown = step; if (win) show(); }
        if (!win) Sleep(50);
    }
    work.join();
    for (const auto& s : pl.lacking) log("update: wrong here, and this update does not carry it: %s", s.c_str());
    for (const auto& s : pl.yours) log("update: changed by hand, a copy is in trr_update\\yours: %s", s.c_str());
    if (ok) log("update: %s is in place: %zu files put, %zu removed", l.version.c_str(), pl.put.size(), pl.remove.size());
    else log("update: failed: %s", why.c_str());
    if (!win) return ok;
    if (!ok && why == "stopped") return false;
    t0 = GetTickCount64();
    const auto idle = [&] { return (answer || by_itself) && GetTickCount64() - t0 > (ok ? 1500u : 6000u); };
    if (!ok) {
        win.say((ko ? L"\uc5c5\ub370\uc774\ud2b8\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \uc9c0\uae08 \ubc84\uc804\uc73c\ub85c \uacc4\uc18d\ud569\ub2c8\ub2e4.\n\n" : L"The update did not work. The game goes on with the version you have.\n\n") + w(why), ko ? L"\uacc4\uc18d" : L"Continue");
        win.wait(idle);
        return false;
    }
    std::wstring line = ko ? L"TRR " + v + L" \uc124\uce58\uac00 \ub05d\ub0ac\uc2b5\ub2c8\ub2e4.\n\n\uac8c\uc784\uc744 \ub2e4\uc2dc \uc2dc\uc791\ud569\ub2c8\ub2e4." : L"TRR " + v + L" is installed.\n\nThe game starts again now.";
    if (by_itself) line = ko ? L"TRR " + v + L" \uc5c5\ub370\uc774\ud2b8\uac00 \ub05d\ub0ac\uc2b5\ub2c8\ub2e4.\n\n\uac8c\uc784\uc744 \ub2e4\uc2dc \uc2dc\uc791\ud569\ub2c8\ub2e4." : L"TRR " + v + L" is ready.\n\nThe game starts again.";
    if (!pl.yours.empty()) line += ko ? L"\n\n\uc9c1\uc811 \uace0\uce58\uc2e0 \ud30c\uc77c\uc740 1\\trr_update\\yours\uc5d0 \ubcf5\uc0ac\ud574 \ub450\uc5c8\uc2b5\ub2c8\ub2e4." : L"\n\nFiles you had changed yourself are kept in 1\\trr_update\\yours.";
    if (!pl.lacking.empty()) line += ko ? L"\n\n\uc190\uc0c1\ub41c \ud30c\uc77c\uc774 \uc788\uc2b5\ub2c8\ub2e4(1\\trr.log \ucc38\uace0). \uc804\uccb4 \uc555\ucd95 \ud30c\uc77c\uc744 \ub2e4\uc2dc \ubc1b\uc544 \ub123\uc5b4 \uc8fc\uc138\uc694." : L"\n\nSome other files are damaged (see 1\\trr.log). Please copy in the full download again.";
    win.say(line, by_itself ? nullptr : ko ? L"\ub2e4\uc2dc \uc2dc\uc791" : L"Start again");
    win.wait(idle);
    return true;
}
// The same game with the same words, as Steam started it (its variables are inherited). The new one waits for this one to end.
bool start_again() {
    wchar_t exe[MAX_PATH], dir[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH) || !GetCurrentDirectoryW(MAX_PATH, dir)) return false;
    std::wstring line = GetCommandLineW();
    SetEnvironmentVariableW(L"TRR_AFTER", std::to_wstring(GetCurrentProcessId()).c_str());
    STARTUPINFOW s{};
    s.cb = sizeof(s);
    if (cfg_testing()) { s.dwFlags = STARTF_USESHOWWINDOW; s.wShowWindow = SW_SHOWNOACTIVATE; }
    PROCESS_INFORMATION p{};
    if (!CreateProcessW(exe, &line[0], nullptr, nullptr, FALSE, 0, nullptr, dir, &s, &p)) return false;
    AllowSetForegroundWindow(p.dwProcessId);
    CloseHandle(p.hThread);
    CloseHandle(p.hProcess);
    return true;
}
// An author's folder, made by hand: Kingsmere without the recipe that the download has.
bool workshop(const std::wstring& dir) {
    return GetFileAttributesW((dir + L"\\trr_city\\city.trc").c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW((dir + L"\\trr_home\\home.recipe").c_str()) == INVALID_FILE_ATTRIBUTES;
}
}  // namespace

void wait_for_last() {
    wchar_t s[16] = L"";
    if (!GetEnvironmentVariableW(L"TRR_AFTER", s, 16)) return;
    SetEnvironmentVariableW(L"TRR_AFTER", nullptr);
    g_again = true;
    if (const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, DWORD(_wtoi(s)))) { WaitForSingleObject(p, 5000); CloseHandle(p); }
}

// From DllMain, before anything of TRR is read: only files here, no window and no waiting.
void begin() {
    if (kept::second()) return;
    const std::string s = recover(cfg_dir(), TRMOD_VERSION);
    if (!s.empty()) log("update: %s", s.c_str());
    if (g_again) { log("update: started again after an update, no look for another"); return; }   // never round and round
    if (cfg_testing() && !cfg_int(L"update", L"test", 0)) return;
    if (!cfg_testing() && workshop(cfg_dir())) { log("update: this folder was not made from a download, so no updates"); return; }
    g_on = true;
    if (!online() || !cfg_int(L"update", L"check", 1)) return;
    g_ask = std::make_shared<Ask>();
    auto* const keep = new std::shared_ptr<Ask>(g_ask);
    const HANDLE t = CreateThread(nullptr, 0, [](void* x) -> DWORD {
        const std::unique_ptr<std::shared_ptr<Ask>> a(static_cast<std::shared_ptr<Ask>*>(x));
        (*a)->ok = fetch_list((*a)->text, (*a)->why);
        SetEvent((*a)->done);
        return 0;
    }, keep, 0, nullptr);
    if (t) CloseHandle(t);
    else { delete keep; g_ask.reset(); }
}

// From the run export.
void at_start() {
    if (!g_on) return;
    g_on = false;
    const std::wstring dir = cfg_dir();
    wchar_t skip[32] = L"";
    cfg_str(L"update", L"skip", L"", skip, 32);
    std::string text, why;
    List l, net;
    bool local = read_text(dir + L"\\trr_update\\trr-update.txt", text) && !text.empty(), got = false;
    if (local && !parse(text, l, why)) { log("update: 1\\trr_update: %s", why.c_str()); local = false; }
    if (local && newer(l.version, TRMOD_VERSION) <= 0) { log("update: 1\\trr_update holds %s, which is not newer", l.version.c_str()); drop_local(dir); local = false; }
    const bool automatic = cfg_int(L"update", L"auto", 1) != 0;
    if (g_ask) {
        if (WaitForSingleObject(g_ask->done, 4000) != WAIT_OBJECT_0) log("update: no answer in time, the next start asks again");
        else if (!g_ask->ok) log("update: %s", g_ask->why.c_str());
        else if (!parse(g_ask->text, net, why)) log("update: GitHub's list: %s", why.c_str());
        else {
            log("update: the latest version is %s", net.version.c_str());
            got = newer(net.version, TRMOD_VERSION) > 0 && (automatic || w(net.version) != skip) && (!local || newer(net.version, l.version) > 0);
        }
        g_ask.reset();
    }
    if (!got && !(local && w(l.version) != skip)) return;
    if (offer(got ? net : l, !got, (got || (cfg_testing() && !cfg_int(L"update", L"answer", 0))) && automatic)) {
        log("update: %s", start_again() ? "the game starts again" : "the game closes; it could not be started again");
        TerminateProcess(GetCurrentProcess(), 0);
    }
}

}  // namespace update
}  // namespace trmod
