#define NOMINMAX
#include "report.h"
#include "common.h"
#include "engine.h"
#include "update_net.h"
#include <algorithm>
#include <cstring>
#include <thread>
#include <vector>
#include <wincodec.h>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace trmod {
namespace report {
namespace {
const wchar_t* const kKind[Kinds][2] = {{L"A problem", L"\ubb38\uc81c"}, {L"An improvement", L"\uac1c\uc120\uc810"}, {L"An idea", L"\uc544\uc774\ub514\uc5b4"}, {L"A new story", L"\uc0c8 \uc2dc\ub098\ub9ac\uc624"}, {L"A new feature", L"\uc0c8 \uae30\ub2a5"}};
const char* const kTag[Kinds] = {"Bug", "Improvement", "Idea", "Story", "Feature"};
const wchar_t* const kHint[Kinds][2] = {
    {L"What happened, and what did you do just before?", L"\ubb34\uc2a8 \uc77c\uc774 \uc788\uc5c8\ub098\uc694? \uc9c1\uc804\uc5d0 \ubb34\uc5c7\uc744 \ud558\uace0 \uacc4\uc168\ub098\uc694?"},
    {L"What would you change here, and how?", L"\ubb34\uc5c7\uc744 \uc5b4\ub5bb\uac8c \ubc14\uafb8\uba74 \uc88b\uc744\uae4c\uc694?"},
    {L"Anything that came to mind.", L"\ub5a0\uc624\ub978 \uc0dd\uac01\uc744 \uc790\uc720\ub86d\uac8c \uc801\uc5b4 \uc8fc\uc138\uc694."},
    {L"Who, where, and what happens to Lara?", L"\ub204\uac00, \uc5b4\ub514\uc11c, \ub77c\ub77c\uc5d0\uac8c \uc5b4\ub5a4 \uc77c\uc774 \uc0dd\uae30\ub098\uc694?"},
    {L"What should Lara or the city be able to do?", L"\ub77c\ub77c\ub098 \ub3c4\uc2dc\uac00 \ubb34\uc5c7\uc744 \ud560 \uc218 \uc788\uc73c\uba74 \uc88b\uc744\uae4c\uc694?"}};
enum { IdKind = 200, IdText = 220, IdHint, IdPicture, IdLog, IdLook };
constexpr UINT kDone = WM_APP + 1;                          // from the sending thread: sent or not, its number or the reason

std::string utf8(const std::wstring& w) {
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), '\0');
    if (!s.empty()) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], int(s.size()), nullptr, nullptr);
    return s;
}
std::string html(const std::string& s) {
    std::string o;
    for (const char c : s) c == '&' ? o += "&amp;" : c == '<' ? o += "&lt;" : c == '>' ? o += "&gt;" : c == '"' ? o += "&quot;" : c == '\0' ? o : o += c;
    return o;
}
std::string base64(const std::string& s) {
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve(s.size() * 4 / 3 + 4);
    for (size_t i = 0; i < s.size(); i += 3) {
        const size_t n = s.size() - i;
        const unsigned v = (unsigned(uint8_t(s[i])) << 16) | (n > 1 ? unsigned(uint8_t(s[i + 1])) << 8 : 0) | (n > 2 ? uint8_t(s[i + 2]) : 0);
        o += k[v >> 18]; o += k[(v >> 12) & 63]; o += n > 1 ? k[(v >> 6) & 63] : '='; o += n > 2 ? k[v & 63] : '=';
    }
    return o;
}
size_t find_i(const std::string& s, const std::string& what, size_t at) {
    const auto it = std::search(s.begin() + std::min(at, s.size()), s.end(), what.begin(), what.end(), [](char a, char b) { return tolower(uint8_t(a)) == tolower(uint8_t(b)); });
    return it == s.end() ? std::string::npos : size_t(it - s.begin());
}
std::string env(const wchar_t* name) {
    wchar_t b[MAX_PATH] = L"";
    const DWORD n = GetEnvironmentVariableW(name, b, MAX_PATH);
    return n && n < MAX_PATH ? utf8(b) : std::string();
}

std::string g_shot;                                        // a BMP, at most 1280 wide
void keep_picture() {
    g_shot.clear();
    const HWND g = game_window();
    RECT r{};
    if (!g || IsIconic(g) || !GetClientRect(g, &r) || r.right < 64 || r.bottom < 64) return;
    POINT at{0, 0};
    ClientToScreen(g, &at);
    const int w = std::min<int>(1280, r.right), h = MulDiv(r.bottom, w, r.right), row = (w * 3 + 3) & ~3;
    const HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
    const HBITMAP map = CreateCompatibleBitmap(screen, w, h);
    const HGDIOBJ was = SelectObject(mem, map);
    SetStretchBltMode(mem, HALFTONE);
    const bool ok = StretchBlt(mem, 0, 0, w, h, screen, at.x, at.y, r.right, r.bottom, SRCCOPY) != 0;
    SelectObject(mem, was);
    BITMAPINFOHEADER i{};
    i.biSize = sizeof(i); i.biWidth = w; i.biHeight = h; i.biPlanes = 1; i.biBitCount = 24;
    BITMAPFILEHEADER f{};
    f.bfType = 0x4D42; f.bfOffBits = sizeof(f) + sizeof(i); f.bfSize = f.bfOffBits + DWORD(row) * DWORD(h);
    std::string b(f.bfSize, '\0');
    memcpy(&b[0], &f, sizeof(f));
    memcpy(&b[sizeof(f)], &i, sizeof(i));
    if (ok && GetDIBits(mem, map, 0, UINT(h), &b[f.bfOffBits], reinterpret_cast<BITMAPINFO*>(&i), DIB_RGB_COLORS) == h &&
        std::any_of(b.begin() + f.bfOffBits, b.end(), [](char c) { return uint8_t(c) > 8; })) g_shot.swap(b);      // (all black: nothing to see)
    DeleteObject(map);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

std::string jpeg_of(const std::string& bmp) {               // on a thread of its own: COM comes and goes with it
    std::string out;
    if (bmp.size() < 54 || FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return out;
    IWICImagingFactory* f = nullptr;
    IWICStream* in = nullptr;
    IWICBitmapDecoder* d = nullptr;
    IWICBitmapFrameDecode* a = nullptr;
    IStream* s = nullptr;
    IWICBitmapEncoder* e = nullptr;
    IWICBitmapFrameEncode* b = nullptr;
    IPropertyBag2* bag = nullptr;
    PROPBAG2 name{};
    wchar_t quality[] = L"ImageQuality";
    name.pstrName = quality;
    VARIANT v{};
    v.vt = VT_R4;
    v.fltVal = .85f;
    HGLOBAL g = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateStream(&in)) &&
        SUCCEEDED(in->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bmp.data())), DWORD(bmp.size()))) &&
        SUCCEEDED(f->CreateDecoderFromStream(in, nullptr, WICDecodeMetadataCacheOnLoad, &d)) && SUCCEEDED(d->GetFrame(0, &a)) &&
        SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &s)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &e)) &&
        SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&b, &bag)) && SUCCEEDED(bag->Write(1, &name, &v)) &&
        SUCCEEDED(b->Initialize(bag)) && SUCCEEDED(b->WriteSource(a, nullptr)) && SUCCEEDED(b->Commit()) && SUCCEEDED(e->Commit()) && SUCCEEDED(GetHGlobalFromStream(s, &g))) {
        STATSTG n{};
        const char* const p = static_cast<const char*>(GlobalLock(g));
        if (p && SUCCEEDED(s->Stat(&n, STATFLAG_NONAME))) out.assign(p, size_t(n.cbSize.QuadPart));
        if (p) GlobalUnlock(g);
    }
    for (IUnknown* const x : {static_cast<IUnknown*>(bag), static_cast<IUnknown*>(b), static_cast<IUnknown*>(e), static_cast<IUnknown*>(s), static_cast<IUnknown*>(a), static_cast<IUnknown*>(d), static_cast<IUnknown*>(in), static_cast<IUnknown*>(f)})
        if (x) x->Release();
    CoUninitialize();
    return out;
}

std::string tail(const wchar_t* name, size_t lines) {
    const HANDLE f = CreateFileW((std::wstring(cfg_dir()) + L"\\" + name).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER n{}, at{};
    GetFileSizeEx(f, &n);
    at.QuadPart = std::max<LONGLONG>(0, n.QuadPart - 32768);
    std::string s(size_t(n.QuadPart - at.QuadPart), '\0');
    DWORD got = 0;
    SetFilePointerEx(f, at, nullptr, FILE_BEGIN);
    if (s.empty() || !ReadFile(f, &s[0], DWORD(s.size()), &got, nullptr)) got = 0;
    CloseHandle(f);
    s.resize(got);
    size_t from = s.size();
    for (size_t k = 0; k <= lines && from; ++k) from = s.rfind('\n', from - 1) == std::string::npos ? 0 : s.rfind('\n', from - 1);
    return s.substr(from ? from + 1 : 0);
}
std::string facts() {
    std::string s = std::string("TRR ") + TRMOD_VERSION + (update::online() ? " (updates itself)" : "") + "\n";
    char b[200];
    if (g_base && in_any_level()) {
        const int level = both::level();
        s += std::string("Game: Tomb Raider ") + (eng::two() ? "II" : "I") + ", level " + std::to_string(level) + "\n";
        const uint8_t* const lara = in_any_level() ? both::lara_item() : nullptr;
        if (lara) {
            const auto at = [&](uint32_t o) { int32_t v; memcpy(&v, lara + o, 4); return v; };
            int16_t room;
            memcpy(&room, lara + tr1::ITEM_ROOM, 2);
            sprintf_s(b, "Lara: x %d y %d z %d room %d\n", at(tr1::ITEM_POS_X), at(tr1::ITEM_POS_Y), at(tr1::ITEM_POS_Z), room);
            s += b;
        }
    }
    DISPLAY_DEVICEW d{};
    d.cb = sizeof(d);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &d, 0); ++i) if (d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) { s += "Graphics card: " + utf8(d.DeviceString) + "\n"; break; }
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    RECT r{};
    if (const HWND g = game_window()) GetClientRect(g, &r);
    if (GlobalMemoryStatusEx(&m)) { sprintf_s(b, "Memory: %llu GB; picture %ld x %ld\n", (m.ullTotalPhys + (1ull << 29)) >> 30, r.right, r.bottom); s += b; }
    return s;
}
bool korean() { return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN; }

Kind g_kind = Bug;
std::wstring g_words;                                      // what was typed and not sent, for the next time
WNDPROC g_edit = nullptr;
HFONT g_font = nullptr;

bool g_sending = false;                                    // the window's thread only
Draft g_out;                                               // what is on its way

Draft draft(HWND w) {
    Draft d;
    d.kind = g_kind;
    d.korean = korean();
    d.text = g_words;
    d.facts = facts();
    if (IsDlgButtonChecked(w, IdPicture)) d.bmp = g_shot;
    if (IsDlgButtonChecked(w, IdLog)) d.log = clean("This session\n" + tail(L"trr.log", 60) + "\nThe session before\n" + tail(L"trr.1.log", 25));
    return d;
}
std::wstring keep(const Draft& d) {                        // the page's file, or nothing
    const std::wstring dir = std::wstring(cfg_dir()) + L"\\trr_reports";
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name, L"\\%04d%02d%02d-%02d%02d%02d.html", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    const std::string p = page(d);
    const HANDLE f = CreateFileW((dir + name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD put = 0;
    const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, p.data(), DWORD(p.size()), &put, nullptr) && put == p.size();
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    log("report: %s, %zu letters, %s", kTag[d.kind], d.text.size(), ok ? "the page is in 1\\trr_reports" : "the page could not be written");
    return ok ? dir + name : std::wstring();
}
void hand_over(HWND w) {
    const std::wstring file = keep(draft(w));
    if (file.empty()) { MessageBeep(MB_ICONWARNING); return; }      // the words stay
    g_words.clear();
    update::open_in_browser(file.c_str());
    DestroyWindow(w);
}
void lock(HWND w, bool on) {
    g_sending = on;
    for (const int id : {int(IdText), int(IdPicture), int(IdLog), int(IdLook), int(IDOK), int(IDCANCEL), int(IdKind), IdKind + 1, IdKind + 2, IdKind + 3, IdKind + 4}) EnableWindow(GetDlgItem(w, id), !on && (id != IdPicture || !g_shot.empty()));
}
void send_now(HWND w) {
    g_out = draft(w);
    lock(w, true);
    SetDlgItemTextW(w, IdHint, korean() ? L"\ubcf4\ub0b4\ub294 \uc911\uc785\ub2c8\ub2e4..." : L"Sending...");
    std::thread([w, d = g_out] {
        std::string number, why, line;
        const std::string body = form(d, jpeg_of(d.bmp), line);
        const bool ok = update::send_report(body, line, number, why);
        log("report: %s, %zu bytes: %s %s", kTag[d.kind], body.size(), ok ? "sent, number" : "not sent,", ok ? number.c_str() : why.c_str());
        auto* const said = new std::string(ok ? number : why);
        if (!PostMessageW(w, kDone, ok, reinterpret_cast<LPARAM>(said))) delete said;
    }).detach();
}
void sent(HWND w, bool ok, const std::string& number) {
    const bool ko = korean();
    if (!ok) {
        lock(w, false);
        SetDlgItemTextW(w, IdHint, ko ? L"\uc9c0\uae08\uc740 \ubcf4\ub0b4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \uae00\uc740 \uadf8\ub300\ub85c \uc788\uc2b5\ub2c8\ub2e4. \u2018\uba3c\uc800 \ud655\uc778\ud558\uae30\u2019\uc5d0 \ub2e4\ub978 \ubc29\ubc95\uc774 \uc788\uc2b5\ub2c8\ub2e4." : L"It could not be sent just now. Your words are safe: \u2018Look it over\u2019 has other ways.");
        MessageBeep(MB_ICONWARNING);
        return;
    }
    g_out.sent = number;
    keep(g_out);                                           // a copy for the player of what went out
    g_out = Draft();
    g_words.clear();
    SetDlgItemTextW(w, IdHint, ((ko ? L"\ubcf4\ub0c8\uc2b5\ub2c8\ub2e4. \uace0\ub9d9\uc2b5\ub2c8\ub2e4! \uc811\uc218 \ubc88\ud638 " : L"Sent. Thank you! Its number is ") + std::wstring(number.begin(), number.end())).c_str());
    SetTimer(w, 1, 2200, nullptr);
}
void leave(HWND w) {
    DestroyWindow(w);
    if (const HWND g = game_window()) SetForegroundWindow(g);
}
void read_words(HWND w) {
    const HWND e = GetDlgItem(w, IdText);
    std::wstring s(size_t(GetWindowTextLengthW(e)) + 1, L'\0');
    s.resize(size_t(GetWindowTextW(e, &s[0], int(s.size()))));
    g_words.swap(s);
}
LRESULT CALLBACK edit_keys(HWND h, UINT m, WPARAM a, LPARAM b) {
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (m == WM_KEYDOWN && ((a == VK_RETURN && ctrl) || a == VK_ESCAPE)) { PostMessageW(GetParent(h), WM_COMMAND, a == VK_ESCAPE ? IDCANCEL : IDOK, 0); return 0; }
    if (m == WM_KEYDOWN && a == 'A' && ctrl) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
    if (m == WM_CHAR && (a == 0x0A || a == 0x1B || a == 0x01)) return 0;
    return CallWindowProcW(g_edit, h, m, a, b);
}
LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    const int id = LOWORD(a);
    if (m == WM_COMMAND && id >= IdKind && id < IdKind + Kinds) {
        g_kind = Kind(id - IdKind);
        SetDlgItemTextW(w, IdHint, kHint[g_kind][korean()]);
        SetFocus(GetDlgItem(w, IdText));
        return 0;
    }
    if (m == kDone) {
        const std::string* const said = reinterpret_cast<const std::string*>(b);
        sent(w, a != 0, *said);
        delete said;
        return 0;
    }
    if (m == WM_TIMER) { g_sending = false; leave(w); return 0; }
    if (g_sending && (m == WM_COMMAND || m == WM_CLOSE)) return 0;
    if (m == WM_COMMAND && (id == IDOK || id == IdLook)) {
        read_words(w);
        if (g_words.find_first_not_of(L" \r\n\t") == std::wstring::npos) { SetFocus(GetDlgItem(w, IdText)); MessageBeep(MB_OK); return 0; }
        id == IDOK && update::online() ? send_now(w) : hand_over(w);
        return 0;
    }
    if (m == WM_CLOSE || (m == WM_COMMAND && id == IDCANCEL)) {
        read_words(w);
        leave(w);
        return 0;
    }
    if (m == WM_DESTROY) { window() = nullptr; return 0; }
    return DefWindowProcW(w, m, a, b);
}
void open() {
    if (window().load()) { SetForegroundWindow(window()); return; }
    if (testctl::background_window()) { log("report: a test, no window"); return; }
    const HINSTANCE inst = GetModuleHandleW(nullptr);
    static bool once = false;
    WNDCLASSW c{};
    c.lpfnWndProc = &proc; c.hInstance = inst; c.lpszClassName = L"TRR-report";
    c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    c.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    if (!once) once = RegisterClassW(&c) != 0;
    const bool ko = korean();
    RECT r{};
    const HWND g = game_window();
    if (!g || !GetWindowRect(g, &r)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    const float k = std::max(.8f, float(r.bottom - r.top) / 1080);
    const auto px = [&](int v) { return int(float(v) * k + .5f); };
    RECT box{0, 0, px(900), px(530)};
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&box, style, FALSE, WS_EX_TOPMOST);
    const int W = box.right - box.left, H = box.bottom - box.top;
    const HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"TRR-report", ko ? L"TRR: \uc81c\ubcf4\uc640 \uc544\uc774\ub514\uc5b4" : L"TRR: tell us", style, (r.left + r.right - W) / 2, (r.top + r.bottom - H) / 2, W, H, nullptr, nullptr, inst, nullptr);
    if (!w) { log("report: no window (%lu)", GetLastError()); return; }
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-px(20), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ko ? L"Malgun Gothic" : L"Segoe UI");
    const auto add = [&](const wchar_t* cls, const wchar_t* label, DWORD s, DWORD ex, int id, int x, int y, int cx, int cy) {
        const HWND h = CreateWindowExW(ex, cls, label, WS_CHILD | WS_VISIBLE | s, px(x), px(y), px(cx), px(cy), w, reinterpret_cast<HMENU>(INT_PTR(id)), inst, nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), 0);
        return h;
    };
    for (int i = 0; i < Kinds; ++i) add(L"BUTTON", kKind[i][ko], BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), 0, IdKind + i, 20 + i * 173, 16, 168, 42);
    add(L"STATIC", kHint[g_kind][ko], SS_NOPREFIX | WS_GROUP, 0, IdHint, 20, 70, 860, 28);
    const HWND e = add(L"EDIT", g_words.c_str(), WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, WS_EX_CLIENTEDGE, IdText, 20, 102, 860, 260);
    add(L"BUTTON", g_shot.empty() ? (ko ? L"\ud654\uba74 \uc0ac\uc9c4 (\ucc0d\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4)" : L"Picture of the game (none could be taken)") : ko ? L"\ubc29\uae08 \ud654\uba74 \uc0ac\uc9c4 \ub123\uae30" : L"Add a picture of the game as it was", BS_AUTOCHECKBOX, 0, IdPicture, 20, 372, 520, 28);
    add(L"BUTTON", ko ? L"TRR \uae30\ub85d(\ub85c\uadf8) \ub123\uae30: \ubb38\uc81c\ub97c \ucc3e\ub294 \ub370 \ub3c4\uc6c0\uc774 \ub429\ub2c8\ub2e4" : L"Add the end of TRR's log: it helps to find a fault", BS_AUTOCHECKBOX, 0, IdLog, 20, 402, 640, 28);
    add(L"STATIC", ko ? L"\uacc4\uc815 \uc5c6\uc774 \ubcf4\ub0c5\ub2c8\ub2e4. TRR\uc744 \ub9cc\ub4dc\ub294 \uc0ac\ub78c\ub9cc \uc77d\uace0, \uc774\ub984\uc774\ub098 \uc778\ud130\ub137 \uc8fc\uc18c\ub294 \ub0a8\uae30\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4." : L"No account needed. Only the maker of TRR reads it; your name and network address are not kept.", SS_NOPREFIX, 0, -1, 20, 436, 860, 28);
    if (update::online()) {
        add(L"BUTTON", ko ? L"\uba3c\uc800 \ud655\uc778\ud558\uae30" : L"Look it over first", BS_PUSHBUTTON, 0, IdLook, 215, 474, 200, 42);
        add(L"BUTTON", ko ? L"\uc9c0\uae08 \ubcf4\ub0b4\uae30 (Ctrl+Enter)" : L"Send now (Ctrl+Enter)", BS_DEFPUSHBUTTON, 0, IDOK, 425, 474, 275, 42);
    } else {
        add(L"BUTTON", ko ? L"\ud655\uc778\ud558\uace0 \ubcf4\ub0b4\uae30 (Ctrl+Enter)" : L"Look it over and send (Ctrl+Enter)", BS_DEFPUSHBUTTON, 0, IDOK, 350, 474, 350, 42);
    }
    add(L"BUTTON", ko ? L"\ub2eb\uae30 (Esc)" : L"Close (Esc)", BS_PUSHBUTTON, 0, IDCANCEL, 710, 474, 170, 42);
    SendMessageW(e, EM_SETLIMITTEXT, 8000, 0);
    CheckRadioButton(w, IdKind, IdKind + Kinds - 1, IdKind + g_kind);
    CheckDlgButton(w, IdPicture, g_shot.empty() ? BST_UNCHECKED : BST_CHECKED);
    EnableWindow(GetDlgItem(w, IdPicture), !g_shot.empty());
    CheckDlgButton(w, IdLog, BST_CHECKED);
    g_edit = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(e, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&edit_keys)));
    window() = w;
    ClipCursor(nullptr);
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    SetFocus(e);
    SendMessageW(e, EM_SETSEL, WPARAM(g_words.size()), LPARAM(g_words.size()));
    SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2);
}
}  // namespace

std::string clean(std::string s) {
    const std::string home = env(L"USERPROFILE"), user = env(L"USERNAME"), pc = env(L"COMPUTERNAME");
    std::string dir = utf8(cfg_dir());
    for (const auto& [what, with] : {std::pair<std::string, const char*>{dir, "1"}, {dir.size() > 2 ? dir.substr(0, dir.rfind('\\')) : "", "GAME"}, {home, "HOME"}, {user, "USER"}, {pc, "PC"}}) {
        if (what.size() < 3) continue;
        for (size_t i = 0; (i = find_i(s, what, i)) != std::string::npos; i += strlen(with)) s.replace(i, what.size(), with);
    }
    for (size_t i = 0; (i = find_i(s, "\\users\\", i)) != std::string::npos;) {      // another account's folder
        const size_t a = i + 7, b = std::min(s.find_first_of("\\/\r\n\"'", a), s.size());
        s.replace(a, b - a, "USER");
        i = a;
    }
    return s;
}

namespace {
std::string text_of(const Draft& d) {
    std::wstring words = d.text;
    words.erase(std::remove(words.begin(), words.end(), L'\r'), words.end());
    return utf8(words) + "\n\n---\n" + d.facts;
}
std::string title_of(const Draft& d) {                     // the kind and the first line
    std::wstring t = d.text.substr(std::min(d.text.find_first_not_of(L" \r\n\t"), d.text.size()));
    t = t.substr(0, t.find_first_of(L"\r\n"));
    if (t.size() > 70) t = t.substr(0, t[69] >= 0xD800 && t[69] < 0xDC00 ? 69 : 70) + L"...";
    return std::string("[") + kTag[d.kind] + "] " + utf8(t);
}
}  // namespace

std::string form(const Draft& d, const std::string& jpeg, std::string& boundary) {
    const std::pair<const char*, std::string> what[] = {{"kind", kTag[d.kind]}, {"title", title_of(d)}, {"text", text_of(d)}, {"log", d.log}, {"version", TRMOD_VERSION}};
    std::string o;
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    do {                                                   // a line that is nowhere in it
        o.clear();
        boundary = "TRR-report-" + std::to_string(t.QuadPart++);
        bool in = jpeg.find(boundary) != std::string::npos;
        for (const auto& [name, s] : what) {
            in = in || s.find(boundary) != std::string::npos;
            o += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\n\r\n" + s + "\r\n";
        }
        if (in) continue;
        if (!jpeg.empty()) o += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"picture\"; filename=\"trr.jpg\"\r\nContent-Type: image/jpeg\r\n\r\n" + jpeg + "\r\n";
        return o + "--" + boundary + "--\r\n";
    } while (true);
}

std::string page(const Draft& d) {
    const bool ko = d.korean, sent = !d.sent.empty();
    const auto say = [&](const wchar_t* en, const wchar_t* k) { return html(utf8(ko ? k : en)); };
    std::string log = d.log;
    for (size_t i = 0; (i = log.find("```", i)) != std::string::npos;) log.replace(i, 3, "'''");
    std::string o = std::string("<!doctype html><html lang=\"") + (ko ? "ko" : "en") + "\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\"><title>TRR</title><style>"
        "body{background:#14120f;color:#ebe6d7;font:17px/1.6 'Segoe UI','Malgun Gothic',sans-serif;max-width:860px;margin:40px auto;padding:0 20px}h1{font-weight:500}"
        "input,textarea{box-sizing:border-box;width:100%;background:#211e19;color:inherit;border:1px solid #57503f;padding:10px;font:inherit}textarea{height:260px}#log{height:150px;font:13px/1.5 Consolas,monospace}"
        "button,a.b{display:inline-block;background:#c9a55c;color:#14120f;border:0;padding:12px 20px;margin:6px 8px 6px 0;font:inherit;cursor:pointer;text-decoration:none}button.q,a.q{background:#3a352b;color:#ebe6d7}"
        "img{max-width:100%;margin-top:8px}label{display:block;margin-top:18px}#say{color:#c9a55c;min-height:1.6em}</style><h1>" + (sent ? say(L"Sent. Its number: ", L"\ubcf4\ub0c8\uc2b5\ub2c8\ub2e4. \uc811\uc218 \ubc88\ud638: ") + html(d.sent) : say(L"Look it over, then send", L"\ud655\uc778\ud558\uace0 \ubcf4\ub0b4\uae30")) + "</h1><p>" +
        (sent ? say(L"This copy on your PC shows what went out.", L"\ubb34\uc5c7\uc744 \ubcf4\ub0c8\ub294\uc9c0 \uc774 PC\uc5d0 \ub0a8\uaca8 \ub454 \uc0ac\ubcf8\uc785\ub2c8\ub2e4.") :
        say(L"Nothing has been sent yet. What you see here is all there is; change or delete what you like. Send needs no account: only the maker of TRR reads it, and your name and network address are not kept. If you would like an answer, write on GitHub or Nexus Mods instead; everybody can read it there, and it needs a free account.",
            L"\uc544\uc9c1 \uc544\ubb34\uac83\ub3c4 \ubcf4\ub0b4\uc9c0 \uc54a\uc558\uc2b5\ub2c8\ub2e4. \uc5ec\uae30 \ubcf4\uc774\ub294 \uac83\uc774 \uc804\ubd80\uc774\ub2c8 \uc790\uc720\ub86d\uac8c \uace0\uce58\uac70\ub098 \uc9c0\uc6b0\uc138\uc694. \ubcf4\ub0b4\uae30\ub294 \uacc4\uc815\uc774 \ud544\uc694 \uc5c6\uace0, TRR\uc744 \ub9cc\ub4dc\ub294 \uc0ac\ub78c\ub9cc \uc77d\uc73c\uba70, \uc774\ub984\uc774\ub098 \uc778\ud130\ub137 \uc8fc\uc18c\ub294 \ub0a8\uae30\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4. \ub2f5\uc744 \ubc1b\uace0 \uc2f6\uc73c\uba74 GitHub\uc774\ub098 Nexus Mods\uc5d0 \uc368 \uc8fc\uc138\uc694. \uadf8\uacf3\uc758 \uae00\uc740 \ub204\uad6c\ub098 \ubcfc \uc218 \uc788\uace0 \ubb34\ub8cc \uacc4\uc815\uc774 \ud544\uc694\ud569\ub2c8\ub2e4.")) +
        "</p><input id=\"title\" value=\"" + html(title_of(d)) + "\"><textarea id=\"body\">\n" + html(text_of(d)) + "</textarea>";
    if (!log.empty()) o += "<label>" + say(L"TRR's log", L"TRR \uae30\ub85d") + "</label><textarea id=\"log\">\n" + html(log) + "</textarea>";
    if (!d.bmp.empty() && !sent) o += "<label><input type=\"checkbox\" id=\"with\" checked style=\"width:auto\"> " + say(L"Send the picture below too", L"\uc544\ub798 \ud654\uba74 \uc0ac\uc9c4\ub3c4 \ud568\uaed8 \ubcf4\ub0b4\uae30") + "</label>";
    if (!sent) o += "<p><button id=\"now\">" + say(L"Send", L"\ubcf4\ub0b4\uae30") + "</button></p>";
    o += "<p id=\"say\"></p><p><button class=\"q\" id=\"send\">" + say(L"Write on GitHub instead", L"GitHub\uc5d0 \uc4f0\uae30") + "</button><button class=\"q\" id=\"copy\">" + say(L"Copy the text", L"\uae00 \ubcf5\uc0ac") +
         "</button><a class=\"b q\" target=\"_blank\" href=\"https://www.nexusmods.com/tombraidertrilogyremastered/mods/1147?tab=posts\">" + say(L"Write on Nexus Mods instead", L"Nexus Mods\uc5d0 \uc4f0\uae30") + "</a></p>";
    if (!d.bmp.empty())
        o += "<label>" + say(L"The picture. On GitHub or Nexus Mods: copy it and paste it into the report with Ctrl+V", L"\ud654\uba74 \uc0ac\uc9c4. GitHub\uc774\ub098 Nexus Mods\uc5d0\ub294 \ubcf5\uc0ac\ud55c \ub4a4 \uae00\uc4f0\uae30 \uce78\uc5d0\uc11c Ctrl+V\ub85c \ubd99\uc5ec \ub123\uc73c\uc138\uc694") + "</label><button class=\"q\" id=\"pic\">" + say(L"Copy the picture", L"\uc0ac\uc9c4 \ubcf5\uc0ac") +
             "</button><button class=\"q\" id=\"save\">" + say(L"Save the picture", L"\uc0ac\uc9c4 \uc800\uc7a5") + "</button><br><img id=\"img\" src=\"data:image/bmp;base64," + base64(d.bmp) + "\">";
    // A long report does not fit into an address: then it goes over the clipboard.
    o += "<script>const $=i=>document.getElementById(i),say=t=>$('say').textContent=t,L={copied:\"" + say(L"Copied.", L"\ubcf5\uc0ac\ud588\uc2b5\ub2c8\ub2e4.") + "\",paste:\"" +
         say(L"The report was too long for the link, so it is on the clipboard: paste it into the form with Ctrl+V.", L"\uae00\uc774 \uae38\uc5b4 \ud074\ub9bd\ubcf4\ub4dc\uc5d0 \ubcf5\uc0ac\ud574 \ub450\uc5c8\uc2b5\ub2c8\ub2e4. \uc5f4\ub9b0 \uce78\uc5d0 Ctrl+V\ub85c \ubd99\uc5ec \ub123\uc73c\uc138\uc694.") + "\",no:\"" +
         say(L"The browser does not allow copying. Mark the text and press Ctrl+C.", L"\ube0c\ub77c\uc6b0\uc800\uac00 \ubcf5\uc0ac\ub97c \ub9c9\uc558\uc2b5\ub2c8\ub2e4. \uae00\uc744 \uc120\ud0dd\ud574 Ctrl+C\ub85c \ubcf5\uc0ac\ud574 \uc8fc\uc138\uc694.") + "\",going:\"" +
         say(L"Sending...", L"\ubcf4\ub0b4\ub294 \uc911\uc785\ub2c8\ub2e4...") + "\",sent:\"" + say(L"Sent. Thank you! Its number: ", L"\ubcf4\ub0c8\uc2b5\ub2c8\ub2e4. \uace0\ub9d9\uc2b5\ub2c8\ub2e4! \uc811\uc218 \ubc88\ud638: ") + "\",fail:\"" +
         say(L"It could not be sent just now. Please try again later, or use one of the ways below.", L"\uc9c0\uae08\uc740 \ubcf4\ub0b4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \uc7a0\uc2dc \ub4a4\uc5d0 \ub2e4\uc2dc \ub20c\ub7ec \ubcf4\uc2dc\uac70\ub098 \uc544\ub798 \ubc29\ubc95\uc744 \uc368 \uc8fc\uc138\uc694.") + "\"};"
         // The site says where it goes; nothing is asked for before the button is pressed.
         "if($('now'))$('now').onclick=async()=>{const b=$('now');b.disabled=true;say(L.going);try{"
         "const to=(await(await fetch('https://linerec.github.io/trr-site/report.json',{cache:'no-store'})).json()).send;if(!/^https:/.test(to))throw 0;"
         "const f=new FormData();f.set('kind','" + kTag[d.kind] + "');f.set('version','" TRMOD_VERSION "');f.set('title',$('title').value);f.set('text',$('body').value);if($('log'))f.set('log',$('log').value);"
         "if($('with')&&$('with').checked)f.set('picture',await new Promise(r=>canvas().toBlob(r,'image/jpeg',.85)),'trr.jpg');"
         "const r=await(await fetch(to,{method:'POST',body:f})).json();if(!r.ok)throw 0;say(L.sent+r.id);b.remove()}catch(e){b.disabled=false;say(L.fail)}};"
         "const all=()=>$('body').value+($('log')&&$('log').value.trim()?'\\n\\n<details><summary>trr.log</summary>\\n\\n```\\n'+$('log').value+'\\n```\\n</details>':'');"
         "const copy=t=>{try{return navigator.clipboard.writeText(t).then(()=>true,()=>false)}catch(e){return Promise.resolve(false)}};"
         "const url=b=>'https://github.com/linerec/tr1-remastered-remastered/issues/new?title='+encodeURIComponent($('title').value)+'&body='+encodeURIComponent(b);"
         "$('copy').onclick=async()=>say(await copy($('title').value+'\\n\\n'+all())?L.copied:L.no);"
         "$('send').onclick=()=>{let u=url(all());if(u.length>7000){copy(all()).then(k=>say(k?L.paste:L.no));u=url('')}window.open(u,'_blank')};"
         "const canvas=()=>{const i=$('img'),c=document.createElement('canvas');c.width=i.naturalWidth;c.height=i.naturalHeight;c.getContext('2d').drawImage(i,0,0);return c};"
         "if($('img')){$('pic').onclick=()=>canvas().toBlob(async b=>{try{await navigator.clipboard.write([new ClipboardItem({'image/png':b})]);say(L.copied)}catch(e){say(L.no)}});"
         "$('save').onclick=()=>{const a=document.createElement('a');a.href=canvas().toDataURL('image/png');a.download='trr.png';a.click()}}</script></html>";
    return o;
}

void install() {
    ask() = &open;
    look() = &keep_picture;
}
}  // namespace report
}  // namespace trmod
