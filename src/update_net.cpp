// The way to GitHub, only in the DLL that is built with TRR_ONLINE (build\online). The other one, the one for download
// sites that do not allow a mod to go online by itself, has no network code at all.
#include "update_net.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace trmod {
namespace update {
void open_in_browser(const wchar_t* what) {                // only when the player asks for it
    using Open = HINSTANCE(WINAPI*)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    static const HMODULE dll = LoadLibraryExW(L"shell32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static const Open open = dll ? reinterpret_cast<Open>(reinterpret_cast<void*>(GetProcAddress(dll, "ShellExecuteW"))) : nullptr;
    if (open) open(nullptr, L"open", what, nullptr, nullptr, SW_SHOWNORMAL);
}
void open_page() { open_in_browser(L"https://linerec.github.io/trr-site/#install"); }
}  // namespace update
}  // namespace trmod
#ifdef TRR_ONLINE
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

namespace trmod {
namespace update {
namespace {
const wchar_t* const kHost = L"github.com";
const char* const kFiles = "/linerec/tr1-remastered-remastered/releases/";
struct Net {
    HINTERNET h;
    explicit Net(HINTERNET x) : h(x) {}
    ~Net() { if (h) WinHttpCloseHandle(h); }
    Net(const Net&) = delete;
    Net& operator=(const Net&) = delete;
};
// Only https, also behind a redirect: WinHTTP checks the certificates and never goes from https to http by itself.
// Nothing about the player is sent; `sink` gets the bytes.
bool get(const std::string& what, const std::wstring& range, int wait_ms, uint64_t limit, Progress& p, const std::function<bool(const char*, DWORD)>& sink, std::string& why) {
    const auto lost = [&](const char* s) { why = std::string(s) + " (" + std::to_string(GetLastError()) + ")"; return false; };
    const Net s(WinHttpOpen(L"TRR", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!s.h) return lost("no network");
    WinHttpSetTimeouts(s.h, wait_ms, wait_ms, wait_ms, wait_ms);
    const Net c(WinHttpConnect(s.h, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    const std::string path = kFiles + what;
    const Net r(c.h ? WinHttpOpenRequest(c.h, L"GET", std::wstring(path.begin(), path.end()).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr);
    if (!r.h) return lost("no connection");
    if (!WinHttpSendRequest(r.h, range.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : range.c_str(), DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(r.h, nullptr))
        return lost("GitHub does not answer");
    DWORD code = 0, n = sizeof(code);
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &n, WINHTTP_NO_HEADER_INDEX);
    if (code != (range.empty() ? 200u : 206u)) { why = "GitHub answers " + std::to_string(code); return false; }
    std::vector<char> b(1u << 16);
    for (uint64_t sum = 0;;) {
        DWORD got = 0;
        if (p.stop) { why = "stopped"; return false; }
        if (!WinHttpReadData(r.h, b.data(), DWORD(b.size()), &got)) return lost("the download broke off");
        if (!got) return true;
        if ((sum += got) > limit) { why = "more came than was asked for"; return false; }
        if (!sink(b.data(), got)) { why = "cannot write in trr_update"; return false; }
    }
}
// A GET, or a POST of `body`; the answer, if it is short and says 200.
bool talk(const std::wstring& url, const std::wstring& head, const std::string& body, std::string& answer, std::string& why) {
    const auto lost = [&](const char* s) { why = std::string(s) + " (" + std::to_string(GetLastError()) + ")"; return false; };
    wchar_t host[256] = L"", path[512] = L"";
    URL_COMPONENTS u{};
    u.dwStructSize = sizeof(u);
    u.lpszHostName = host; u.dwHostNameLength = 256;
    u.lpszUrlPath = path; u.dwUrlPathLength = 512;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) { why = "no https address"; return false; }
    const Net s(WinHttpOpen(L"TRR", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!s.h) return lost("no network");
    WinHttpSetTimeouts(s.h, 5000, 5000, 15000, 15000);
    const Net c(WinHttpConnect(s.h, host, u.nPort, 0));
    const Net r(c.h ? WinHttpOpenRequest(c.h, body.empty() ? L"GET" : L"POST", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr);
    if (!r.h) return lost("no connection");
    if (!WinHttpSendRequest(r.h, head.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : head.c_str(), DWORD(-1), body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()), DWORD(body.size()), DWORD(body.size()), 0) ||
        !WinHttpReceiveResponse(r.h, nullptr)) return lost("no answer");
    DWORD code = 0, n = sizeof(code), got = 0;
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &n, WINHTTP_NO_HEADER_INDEX);
    if (code != 200) { why = "the answer is " + std::to_string(code); return false; }
    char b[1024];
    for (answer.clear(); answer.size() < 8192 && WinHttpReadData(r.h, b, sizeof(b), &got) && got;) answer.append(b, got);
    return true;
}
std::string field(const std::string& json, const char* name) {      // of a flat one of ours
    const size_t k = json.find(std::string("\"") + name + "\""), a = k == std::string::npos ? k : json.find('"', json.find(':', k));
    const size_t b = a == std::string::npos ? a : json.find('"', a + 1);
    return b == std::string::npos ? std::string() : json.substr(a + 1, b - a - 1);
}
}  // namespace

bool online() { return true; }
// The site says where reports go, so that the place can change, or close, without a new TRR.
bool send_report(const std::string& form, const std::string& boundary, std::string& number, std::string& why) {
    std::string a;
    if (!talk(L"https://linerec.github.io/trr-site/report.json", L"", "", a, why)) return false;
    const std::string to = field(a, "send");
    if (!talk(std::wstring(to.begin(), to.end()), L"Content-Type: multipart/form-data; boundary=" + std::wstring(boundary.begin(), boundary.end()), form, a, why)) return false;
    number = field(a, "id");
    if (number.empty()) why = "no number came back";
    return !number.empty();
}
bool fetch_list(std::string& text, std::string& why) {
    Progress p;
    text.clear();
    return get("latest/download/trr-update.txt", L"", 4000, 8u << 20, p, [&](const char* d, DWORD n) { text.append(d, n); return true; }, why);
}
bool fetch_pack(const Pack& k, uint64_t at, uint64_t n, const std::wstring& to, Progress& p, std::string& why) {
    const HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) { why = "cannot write in trr_update"; return false; }
    uint64_t sum = 0;
    const std::wstring range = L"Range: bytes=" + std::to_wstring(at) + L"-" + std::to_wstring(at + n - 1);
    const bool ok = get("download/" + k.tag + "/" + k.name, range, 20000, n, p, [&](const char* d, DWORD c) {
        DWORD put = 0;
        sum += c; p.done += c;
        return WriteFile(f, d, c, &put, nullptr) && put == c;
    }, why);
    CloseHandle(f);
    if (ok && sum != n) { why = "the download broke off"; return false; }
    return ok;
}
}  // namespace update
}  // namespace trmod
#else
namespace trmod {
namespace update {
bool online() { return false; }
bool send_report(const std::string&, const std::string&, std::string&, std::string& why) { why = "offline version"; return false; }
bool fetch_list(std::string&, std::string& why) { why = "offline version"; return false; }
bool fetch_pack(const Pack&, uint64_t, uint64_t, const std::wstring&, Progress&, std::string& why) { why = "offline version"; return false; }
}  // namespace update
}  // namespace trmod
#endif
