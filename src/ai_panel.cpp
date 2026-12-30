// The AI panel (Graphics panels, kPanelAi): the Home companion (laras_home\world\world.py, Python) set up and started
// from inside the game, with the mouse and typed text instead of Home.cmd's questions in a console.
//
// The game itself never goes online: it starts the companion (python -B -I -X utf8 world.py ...) when asked to, as a
// child that dies with the game (a job object), and stops it. Everything the companion sends, it sends itself. A key
// typed here is kept for this Windows user in %LOCALAPPDATA%\TRR\ai_keys.ini (never in trr.ini, the game's folder or
// the log) and handed to the companion in its environment only, under the name it reads (ANTHROPIC_API_KEY ...).
// Its output goes to trr_companion.log beside trr.log; the panel shows its last line when it stops.
#include "common.h"
#include "ai_companion.h"
#include "city_thought.h"

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace trmod {
namespace {
using namespace aicomp;

// ------------------------------------------------------------------------------------------------ settings ([ai])
struct Settings {
    int service = 0;
    std::wstring model[kServices];
    std::wstring server[kServices];
    bool background = false;   // the townsfolk's timetables and street talk from the AI too (more requests)
    int requests = 24;         // at most this many requests a run
    int interval = 4;          // seconds between requests at the least
    int language = 0;          // 0 the game's, 1 English, 2 Korean
    bool autostart = false;    // started with the game
    std::wstring folder;       // where world.py is (blank: looked for)
    std::wstring python;       // python.exe (blank: looked for)
};
Settings g_set;
bool g_loaded = false;
std::mutex g_mx;   // the menu thread works the panel; the test channel and the start run elsewhere

const wchar_t* const kLanguage[3] = {L"The game\u2019s", L"English", L"Korean"};
const wchar_t* const kMark[3] = {L"Off", L"A dot", L"A dot and the name"};

std::wstring cfg_text(const wchar_t* key, const wchar_t* def = L"") {
    wchar_t buf[512];
    cfg_str(L"ai", key, def, buf, 512);
    return trimmed(buf);
}

void load() {
    if (g_loaded) return;
    g_loaded = true;
    g_set.service = cfg_int(L"ai", L"service", 0);
    if (g_set.service < 0 || g_set.service >= kServices) g_set.service = 0;
    for (int i = 0; i < kServices; ++i) {
        const Service& s = service(i);
        if (!s.provider) continue;
        wchar_t k[48];
        swprintf_s(k, L"model_%ls", s.provider);
        g_set.model[i] = cfg_text(k);
        if (s.server) {
            swprintf_s(k, L"server_%ls", s.provider);
            g_set.server[i] = cfg_text(k);
        }
    }
    g_set.background = cfg_int(L"ai", L"background", 0) != 0;
    g_set.requests = cfg_int(L"ai", L"requests", 24);
    g_set.interval = cfg_int(L"ai", L"interval", 4);
    g_set.language = cfg_int(L"ai", L"language", 0);
    if (g_set.language < 0 || g_set.language > 2) g_set.language = 0;
    g_set.autostart = cfg_int(L"ai", L"autostart", 0) != 0;
    g_set.folder = cfg_text(L"companion");
    g_set.python = cfg_text(L"python");
}

void save() {
    cfg_set_int(L"ai", L"service", g_set.service);
    for (int i = 0; i < kServices; ++i) {
        const Service& s = service(i);
        if (!s.provider) continue;
        wchar_t k[48];
        swprintf_s(k, L"model_%ls", s.provider);
        if (s.model) cfg_set_str(L"ai", k, g_set.model[i].c_str());
        if (s.server) {
            swprintf_s(k, L"server_%ls", s.provider);
            cfg_set_str(L"ai", k, g_set.server[i].c_str());
        }
    }
    cfg_set_int(L"ai", L"background", g_set.background ? 1 : 0);
    cfg_set_int(L"ai", L"requests", g_set.requests);
    cfg_set_int(L"ai", L"interval", g_set.interval);
    cfg_set_int(L"ai", L"language", g_set.language);
    cfg_set_int(L"ai", L"autostart", g_set.autostart ? 1 : 0);
    cfg_set_str(L"ai", L"companion", g_set.folder.c_str());
    cfg_set_str(L"ai", L"python", g_set.python.c_str());
    cfg_set_int(L"residents", L"ai_indicator", ai_indicator());
}

// ------------------------------------------------------------------------------------------------ the saved keys
std::wstring keys_file(bool make) {
    wchar_t app[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", app, MAX_PATH);
    if (!n || n >= MAX_PATH) return L"";
    std::wstring dir = std::wstring(app) + L"\\TRR";
    if (make) CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\ai_keys.ini";
}
std::wstring saved_key(const wchar_t* name) {
    if (!name) return L"";
    const std::wstring f = keys_file(false);
    if (f.empty()) return L"";
    wchar_t buf[512] = L"";
    GetPrivateProfileStringW(L"keys", name, L"", buf, 512, f.c_str());
    std::wstring k = trimmed(buf);
    SecureZeroMemory(buf, sizeof buf);
    return k;
}
void save_key(const wchar_t* name, const std::wstring& key) {
    const std::wstring f = keys_file(true);
    if (!name || f.empty()) return;
    if (!WritePrivateProfileStringW(L"keys", name, key.empty() ? nullptr : key.c_str(), f.c_str()))
        log("ai: the key could not be saved (%lu)", GetLastError());
    else log("ai: %ls key %s", name, key.empty() ? "forgotten" : "saved");
}
bool env_has(const wchar_t* var) {
    if (!var) return false;
    wchar_t buf[8];
    const DWORD n = GetEnvironmentVariableW(var, buf, 8);
    return n > 0;
}

// ------------------------------------------------------------------------------------------------ finding things
bool file_there(const std::wstring& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
std::wstring full(const std::wstring& p) {
    wchar_t out[MAX_PATH];
    const DWORD n = GetFullPathNameW(p.c_str(), MAX_PATH, out, nullptr);
    return n && n < MAX_PATH ? std::wstring(out) : p;
}
// The folder with world.py: as set, else beside the game's TRR files.
std::wstring world_folder() {
    if (!g_set.folder.empty()) {
        std::wstring f = g_set.folder;
        if (f.size() > 9 && _wcsicmp(f.c_str() + f.size() - 9, L"\\world.py") == 0) f.resize(f.size() - 9);
        while (!f.empty() && (f.back() == L'\\' || f.back() == L'/')) f.pop_back();
        return file_there(f + L"\\world.py") ? f : L"";
    }
    const wchar_t* tries[] = {L"\\laras_home\\world", L"\\world", L"\\TRR\\world", L"\\..\\laras_home\\world"};
    for (const wchar_t* t : tries) {
        const std::wstring f = full(std::wstring(cfg_dir()) + t);
        if (file_there(f + L"\\world.py")) return f;
    }
    return L"";
}
std::wstring python_exe() {
    if (!g_set.python.empty()) return file_there(g_set.python) ? g_set.python : L"";
    wchar_t out[MAX_PATH];
    for (const wchar_t* name : {L"python.exe", L"py.exe"})
        if (SearchPathW(nullptr, name, nullptr, MAX_PATH, out, nullptr)) return out;
    return L"";
}

// ------------------------------------------------------------------------------------------------ the companion
struct Child {
    HANDLE proc = nullptr;
    ULONGLONG started = 0;
    std::wstring out;   // its output file
};
HANDLE g_job = nullptr;
Child g_run, g_check;
bool g_stopped = false;           // it ran and stopped (by itself, or by Stop)
std::wstring g_last;              // its output's last line, when it stopped
std::wstring g_refused;           // why Start did nothing
int g_run_service = -1;           // the service it runs for
bool g_changed = false;           // a setting changed since it started
std::vector<CheckLine> g_checked; // the last Check
bool g_checking = false;

std::wstring last_line(const std::wstring& path, std::vector<std::wstring>* all = nullptr) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"";
    LARGE_INTEGER size{};
    GetFileSizeEx(f, &size);
    const LONGLONG want = size.QuadPart > 8192 ? 8192 : size.QuadPart;
    LARGE_INTEGER at;
    at.QuadPart = size.QuadPart - want;
    SetFilePointerEx(f, at, nullptr, FILE_BEGIN);
    std::string bytes(static_cast<size_t>(want), '\0');
    DWORD got = 0;
    if (want > 0) ReadFile(f, &bytes[0], static_cast<DWORD>(want), &got, nullptr);
    CloseHandle(f);
    bytes.resize(got);
    std::wstring text(bytes.size(), L'\0');
    const int n = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), &text[0],
                                      static_cast<int>(text.size()));
    text.resize(n > 0 ? n : 0);
    std::wstring last, line;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == L'\n') {
            line = trimmed(line);
            if (!line.empty()) {
                last = line;
                if (all) all->push_back(line);
            }
            line.clear();
        } else {
            line += text[i];
        }
    }
    return last;
}

// The environment it is given: ours, with the key (or keys, for Auto and Check) it may use put in.
std::vector<wchar_t> environment(int svc, bool every_key) {
    std::vector<std::wstring> put;
    auto add_key = [&](int i) {
        const Service& s = service(i);
        if (!s.key_env) return;
        std::wstring k = saved_key(s.key_name);
        if (k.empty()) return;
        put.push_back(std::wstring(s.key_env) + L"=" + k);
        SecureZeroMemory(&k[0], k.size() * sizeof(wchar_t));
        if (s.server) {   // (the companion uses the key only with the address it was saved for)
            const std::wstring& e = g_set.server[i];
            if (!e.empty()) put.push_back(L"TRR_WORLD_ENDPOINT=" + e);
            if (!g_set.model[i].empty()) put.push_back(L"TRR_WORLD_MODEL=" + g_set.model[i]);
        }
    };
    if (every_key) {
        for (int i = 0; i < kServices; ++i) add_key(i);
    } else {
        add_key(svc);
    }
    std::vector<wchar_t> block;
    if (wchar_t* env = GetEnvironmentStringsW()) {
        for (const wchar_t* p = env; *p; p += wcslen(p) + 1) {
            bool replaced = false;
            for (const std::wstring& q : put) {
                const size_t eq = q.find(L'=');
                if (_wcsnicmp(p, q.c_str(), eq + 1) == 0) replaced = true;
            }
            if (replaced) continue;
            block.insert(block.end(), p, p + wcslen(p) + 1);
        }
        FreeEnvironmentStringsW(env);
    }
    for (std::wstring& q : put) {
        block.insert(block.end(), q.begin(), q.end());
        block.push_back(L'\0');
        SecureZeroMemory(&q[0], q.size() * sizeof(wchar_t));
    }
    block.push_back(L'\0');
    return block;
}

bool launch(const std::wstring& args, int svc, bool every_key, const wchar_t* out_name, Child* c, std::wstring* why) {
    const std::wstring py = python_exe(), folder = world_folder();
    if (py.empty()) { *why = L"Python not found (python.org; or set its path below)"; return false; }
    if (folder.empty()) { *why = L"world.py not found: set the companion\u2019s folder below"; return false; }
    if (!g_job) {
        g_job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
        lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (g_job) SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &lim, sizeof lim);
    }
    c->out = std::wstring(cfg_dir()) + L"\\" + out_name;
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE out = CreateFileW(c->out.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &sa,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    if (out == INVALID_HANDLE_VALUE || in == INVALID_HANDLE_VALUE) {
        if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
        if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
        *why = L"Its output file could not be made beside trr.log";
        return false;
    }
    // only these two handles are inherited (not every inheritable handle the game has)
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<char> attr_buf(size);
    auto* attr = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attr_buf.data());
    HANDLE inherit[2] = {in, out};
    const bool attr_ok = InitializeProcThreadAttributeList(attr, 1, 0, &size) &&
                         UpdateProcThreadAttribute(attr, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit,
                                                   nullptr, nullptr);
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = in;
    si.StartupInfo.hStdOutput = out;
    si.StartupInfo.hStdError = out;
    si.lpAttributeList = attr_ok ? attr : nullptr;
    std::wstring cmd = quoted(py) + L" -B -I -X utf8 " + quoted(folder + L"\\world.py") + L" " + args;
    std::vector<wchar_t> line(cmd.begin(), cmd.end());
    line.push_back(L'\0');
    std::vector<wchar_t> env = environment(svc, every_key);
    PROCESS_INFORMATION pi{};
    const DWORD flags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED |
                        (attr_ok ? EXTENDED_STARTUPINFO_PRESENT : 0);
    const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, flags, env.data(), folder.c_str(),
                                   &si.StartupInfo, &pi);
    const DWORD err = GetLastError();
    SecureZeroMemory(env.data(), env.size() * sizeof(wchar_t));
    if (attr_ok) DeleteProcThreadAttributeList(attr);
    CloseHandle(out);
    CloseHandle(in);
    if (!ok) {
        log("ai: the companion could not be started (%lu)", err);
        *why = L"Python could not be started";
        return false;
    }
    if (g_job) AssignProcessToJobObject(g_job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    c->proc = pi.hProcess;
    c->started = GetTickCount64();
    return true;
}

bool running(Child& c) {
    if (!c.proc) return false;
    if (WaitForSingleObject(c.proc, 0) == WAIT_TIMEOUT) return true;
    DWORD code = 0;
    GetExitCodeProcess(c.proc, &code);
    CloseHandle(c.proc);
    c.proc = nullptr;
    if (&c == &g_run) {
        g_stopped = true;
        g_last = last_line(c.out);
        log("ai: the companion stopped (exit %lu)", code);
    } else {
        std::vector<std::wstring> lines;
        last_line(c.out, &lines);
        g_checked.clear();
        for (const std::wstring& l : lines) {
            CheckLine cl;
            if (parse_check(l, &cl)) g_checked.push_back(cl);
        }
        g_checking = false;
        log("ai: checked (%zu lines)", g_checked.size());
    }
    return false;
}

void start() {
    g_refused.clear();
    const Service& s = service(g_set.service);
    const std::wstring need = missing(g_set.service, g_set.model[g_set.service], g_set.server[g_set.service]);
    if (!need.empty()) { g_refused = need; return; }
    const std::wstring args = companion_args(g_set.service, g_set.model[g_set.service], g_set.server[g_set.service],
                                             g_set.requests, g_set.interval, g_set.background, g_set.language);
    std::wstring why;
    if (!launch(args, g_set.service, s.provider && wcscmp(s.provider, L"auto") == 0, L"trr_companion.log", &g_run, &why)) {
        g_refused = why;
        return;
    }
    g_stopped = false;
    g_last.clear();
    g_run_service = g_set.service;
    g_changed = false;
    log("ai: the companion started (%ls)", s.label);
}

void stop() {
    if (!g_run.proc) return;
    TerminateProcess(g_run.proc, 0);
    WaitForSingleObject(g_run.proc, 2000);
    running(g_run);
    g_last = L"Stopped from the panel";
}

void check() {
    if (g_checking) return;
    std::wstring why;
    if (!launch(L"--check", g_set.service, true, L"trr_companion_check.txt", &g_check, &why)) {
        g_checked.clear();
        CheckLine l;
        l.verdict = true;
        l.why = why;
        g_checked.push_back(l);
        return;
    }
    g_checking = true;
    g_checked.clear();
}

// ------------------------------------------------------------------------------------------------ the rows
enum Row { R_STATUS, R_START, R_AUTOSTART, R_SERVICE, R_MODEL, R_SERVER, R_KEY, R_KEY_FORGET, R_CHECK, R_CHECKED,
           R_BACKGROUND, R_REQUESTS, R_INTERVAL, R_LANGUAGE, R_MARK, R_FOLDER, R_PYTHON };
struct RowRef { Row row; int sub; };

std::vector<RowRef> rows() {
    const Service& s = service(g_set.service);
    std::vector<RowRef> r = {{R_STATUS, 0}, {R_START, 0}, {R_AUTOSTART, 0}, {R_SERVICE, 0}};
    if (s.model) r.push_back({R_MODEL, 0});
    if (s.server) r.push_back({R_SERVER, 0});
    if (s.key_env) {
        r.push_back({R_KEY, 0});
        if (!saved_key(s.key_name).empty()) r.push_back({R_KEY_FORGET, 0});
    }
    r.push_back({R_CHECK, 0});
    for (int i = 0; i < static_cast<int>(g_checked.size()); ++i) r.push_back({R_CHECKED, i});
    if (s.provider) {
        r.push_back({R_BACKGROUND, 0});
        r.push_back({R_REQUESTS, 0});
        r.push_back({R_INTERVAL, 0});
    }
    r.push_back({R_LANGUAGE, 0});
    r.push_back({R_MARK, 0});
    r.push_back({R_FOLDER, 0});
    r.push_back({R_PYTHON, 0});
    return r;
}

void status_text(wchar_t* out, size_t n) {
    wchar_t label[20] = L"";
    uint32_t lines = 0;
    const int st = ai_companion(label, 20, &lines);
    const bool mine = running(g_run);
    if (st >= 2) {
        if (lines) swprintf_s(out, n, L"%ls, %ls \u00B7 %u AI lines", label[0] ? label : L"AI",
                              st == 3 ? L"answering" : L"connected", lines);
        else swprintf_s(out, n, L"%ls, %ls", label[0] ? label : L"AI", st == 3 ? L"answering" : L"connected");
    } else if (st == 1) {
        wcscpy_s(out, n, L"Built-in lines");
    } else if (mine) {
        const ULONGLONG age = GetTickCount64() - g_run.started;
        wcscpy_s(out, n, age < 12000 ? L"Starting\u2026" : L"Running (it answers in Lara\u2019s Home)");
    } else if (!g_refused.empty()) {
        swprintf_s(out, n, L"%ls", g_refused.c_str());
    } else if (g_stopped) {
        swprintf_s(out, n, L"Stopped: %ls", g_last.empty() ? L"no message" : g_last.c_str());
    } else {
        wcscpy_s(out, n, L"Not running");
    }
    if (st >= 2) {                                          // what the city's talks have used (city_thought.h)
        wchar_t used[64];
        thought::budget_text(used, 64, false);
        if (used[0] && wcslen(out) + wcslen(used) + 4 < n) { wcscat_s(out, n, L" \u00B7 "); wcscat_s(out, n, used); }
    }
    if (mine && g_changed && wcslen(out) + 24 < n) wcscat_s(out, n, L" (Restart to apply)");
}

void row_info(const RowRef& ref, RockRowInfo* r) {
    *r = RockRowInfo{};
    const Service& s = service(g_set.service);
    switch (ref.row) {
        case R_STATUS:
            r->name = L"Companion";
            r->group = L"COMPANION";
            r->desc = L"The program that gives the townsfolk their words: an AI you choose below, or lines written in "
                      L"advance. It runs beside the game; the game itself never goes online. Its messages: "
                      L"trr_companion.log beside trr.log.";
            r->kind = 4;
            status_text(r->value, 64);
            return;
        case R_START: {
            const bool on = running(g_run);
            r->name = on ? L"Stop the companion" : L"Start the companion";
            r->desc = s.provider
                          ? L"Start: what Lara asks, the residents\u2019 notes and the recent talk go to the service "
                            L"chosen below, up to the requests set; with a key, each answer may cost money. Stop ends "
                            L"it; so does closing the game."
                          : L"Start: the townsfolk speak their built-in lines (nothing is sent anywhere). Stop ends it; "
                            L"so does closing the game.";
            r->kind = 6;
            wcscpy_s(r->value, on ? (g_changed ? L"Restart" : L"Stop") : L"Start");
            return;
        }
        case R_AUTOSTART:
            r->name = L"Start with the game";
            r->desc = L"Starts the companion as set here whenever the game starts (it stops when the game closes).";
            r->kind = 0;
            r->on = g_set.autostart;
            return;
        case R_SERVICE:
            r->name = L"Service";
            r->group = L"SERVICE";
            r->desc = s.about;
            r->kind = 1;
            wcscpy_s(r->value, s.label);
            return;
        case R_MODEL: {
            const std::wstring& m = g_set.model[g_set.service];
            r->name = L"Model";
            r->desc = s.model_needed ? L"The model\u2019s name as the server knows it (llama3.2, qwen3:8b ...). Click "
                                       L"or Enter to type; Ctrl+V pastes."
                                     : L"Blank: the companion\u2019s own choice, a small quick model. Or type the "
                                       L"model\u2019s name (Ctrl+V pastes).";
            r->kind = 5;
            wcscpy_s(r->value, !m.empty() ? m.c_str() : s.model_needed ? L"Required" : L"Default");
            r->dim = m.empty();
            return;
        }
        case R_SERVER: {
            const std::wstring& e = g_set.server[g_set.service];
            r->name = L"Server address";
            r->desc = s.server_default ? L"Blank: Ollama on this PC (127.0.0.1:11434). LM Studio is usually "
                                         L"http://127.0.0.1:1234/v1/chat/completions."
                                       : L"The full Chat Completions address, https://.../v1/chat/completions.";
            r->kind = 5;
            const std::wstring shown = !e.empty() ? e : s.server_default ? std::wstring(L"Ollama on this PC") : L"Required";
            wcsncpy_s(r->value, shown.c_str(), _TRUNCATE);
            r->dim = e.empty();
            return;
        }
        case R_KEY: {
            const std::wstring k = saved_key(s.key_name);
            r->name = L"API key";
            r->desc = L"Click and paste the key (Ctrl+V), then Enter. Kept for this Windows user only "
                      L"(%LOCALAPPDATA%\\TRR\\ai_keys.ini), shown as its last four characters, and given to the "
                      L"companion alone.";
            r->kind = 5;
            r->secret = true;
            if (!k.empty()) swprintf_s(r->value, L"Saved %ls", masked(k).c_str());
            else if (env_has(s.key_env)) swprintf_s(r->value, L"From Windows (%ls)", s.key_env);
            else wcscpy_s(r->value, L"Not set");
            r->dim = k.empty();
            return;
        }
        case R_KEY_FORGET:
            r->name = L"Forget the saved key";
            r->desc = L"Removes the key kept for this service from this PC.";
            r->kind = 6;
            wcscpy_s(r->value, L"Forget");
            return;
        case R_CHECK:
            r->name = L"What is ready";
            r->desc = L"Asks the companion which services it could use now: the keys there are, a local server that "
                      L"answers, Claude Code or Codex installed. Nothing is sent to any AI.";
            r->kind = 6;
            wcscpy_s(r->value, g_checking ? L"Checking\u2026" : L"Check");
            if (g_checking) running(g_check);
            return;
        case R_CHECKED: {
            const CheckLine& l = g_checked[static_cast<size_t>(ref.sub)];
            r->kind = 4;
            if (l.verdict) {
                r->name = L"Auto would use";
                r->desc = L"The first ready one, in the order above.";
                wcsncpy_s(r->value, l.why.c_str(), _TRUNCATE);
            } else {
                static thread_local wchar_t names[8][32];
                wcsncpy_s(names[ref.sub % 8], l.label.c_str(), _TRUNCATE);
                r->name = names[ref.sub % 8];
                r->desc = L"What the companion found for this one.";
                swprintf_s(r->value, L"%ls%ls", l.ready ? L"Ready \u00B7 " : L"", l.why.c_str());
                r->dim = !l.ready;
            }
            return;
        }
        case R_BACKGROUND:
            r->name = L"Townsfolk talk on their own";
            r->group = L"HOW MUCH";
            r->desc = L"Off: the AI answers only when Lara asks. On: it also writes the residents\u2019 day plans and "
                      L"what they say to each other in the street (many more requests).";
            r->kind = 0;
            r->on = g_set.background;
            return;
        case R_REQUESTS:
            r->name = L"Requests a run, at most";
            r->desc = L"The companion stops asking the AI after this many in one run and goes on with the built-in "
                      L"lines. A whole talk in the city counts as one, and as none with a signed-in plan. 0: no limit.";
            r->kind = 2;
            r->frac = g_set.requests / 400.0f;
            if (g_set.requests) swprintf_s(r->value, L"%d", g_set.requests);
            else wcscpy_s(r->value, L"No limit");
            return;
        case R_INTERVAL:
            r->name = L"Seconds between requests";
            r->desc = L"The least time between two requests.";
            r->kind = 2;
            r->frac = g_set.interval / 30.0f;
            swprintf_s(r->value, L"%d s", g_set.interval);
            return;
        case R_LANGUAGE:
            r->name = L"Language";
            r->group = s.provider ? nullptr : L"HOW MUCH";
            r->desc = L"What the townsfolk speak. The game\u2019s: as the game is set, else English.";
            r->kind = 1;
            wcscpy_s(r->value, kLanguage[g_set.language]);
            return;
        case R_MARK: {
            const int m = ai_indicator();
            r->name = L"Mark on the screen";
            r->group = L"SCREEN";
            r->desc = L"Bottom right while the companion runs: a dim ring for built-in lines, a green dot while an AI is "
                      L"connected (its name for a few seconds), a ring round it while it answers, gold while a line it "
                      L"wrote is up.";
            r->kind = 1;
            wcscpy_s(r->value, kMark[m < 0 || m > 2 ? 2 : m]);
            return;
        }
        case R_FOLDER: {
            const std::wstring f = world_folder();
            r->name = L"Companion folder";
            r->group = L"FILES";
            r->desc = L"The folder with world.py (laras_home\\world in the TRR source). Blank: looked for beside the "
                      L"game\u2019s TRR files.";
            r->kind = 5;
            if (!g_set.folder.empty()) wcsncpy_s(r->value, (f.empty() ? L"Not found: " + g_set.folder : f).c_str(), _TRUNCATE);
            else wcsncpy_s(r->value, f.empty() ? L"Not found" : f.c_str(), _TRUNCATE);
            r->dim = f.empty();
            return;
        }
        case R_PYTHON: {
            const std::wstring p = python_exe();
            r->name = L"Python";
            r->desc = L"python.exe (3.10 or newer). Blank: the one Windows finds.";
            r->kind = 5;
            wcsncpy_s(r->value, p.empty() ? L"Not found" : p.c_str(), _TRUNCATE);
            r->dim = p.empty();
            return;
        }
    }
}

bool row_at(int i, RowRef* out) {
    const std::vector<RowRef> r = rows();
    if (i < 0 || i >= static_cast<int>(r.size())) return false;
    *out = r[static_cast<size_t>(i)];
    return true;
}
}  // namespace

int ai_panel_rows() {
    std::lock_guard<std::mutex> lk(g_mx);
    load();
    return static_cast<int>(rows().size());
}

void ai_panel_row(int i, RockRowInfo* r) {
    std::lock_guard<std::mutex> lk(g_mx);
    load();
    RowRef ref;
    if (!row_at(i, &ref)) { *r = RockRowInfo{}; return; }
    row_info(ref, r);
}

void ai_panel_step(int i, int dir) {
    std::lock_guard<std::mutex> lk(g_mx);
    load();
    RowRef ref;
    if (!row_at(i, &ref)) return;
    const bool on = g_run.proc != nullptr;
    switch (ref.row) {
        case R_START:
            if (dir) return;
            if (on && g_changed) { stop(); start(); }
            else if (on) stop();
            else start();
            return;
        case R_AUTOSTART: g_set.autostart = !g_set.autostart; return;
        case R_SERVICE:
            g_set.service = (g_set.service + (dir < 0 ? kServices - 1 : 1)) % kServices;
            g_refused.clear();
            break;
        case R_KEY_FORGET:
            if (dir) return;
            save_key(service(g_set.service).key_name, L"");
            break;
        case R_CHECK:
            if (dir == 0) check();
            return;
        case R_BACKGROUND: g_set.background = !g_set.background; break;
        case R_REQUESTS:
            if (!dir) return;
            g_set.requests += 8 * dir;
            g_set.requests = g_set.requests < 0 ? 0 : (g_set.requests > 400 ? 400 : g_set.requests);
            break;
        case R_INTERVAL:
            if (!dir) return;
            g_set.interval += dir;
            g_set.interval = g_set.interval < 1 ? 1 : (g_set.interval > 30 ? 30 : g_set.interval);
            break;
        case R_LANGUAGE: g_set.language = (g_set.language + (dir < 0 ? 2 : 1)) % 3; break;
        case R_MARK: ai_indicator_set((ai_indicator() + (dir < 0 ? 2 : 1)) % 3); return;
        default: return;
    }
    if (on) g_changed = true;
}

void ai_panel_set(int i, float frac) {
    std::lock_guard<std::mutex> lk(g_mx);
    RowRef ref;
    if (!row_at(i, &ref)) return;
    frac = frac < 0 ? 0 : (frac > 1 ? 1 : frac);
    if (ref.row == R_REQUESTS) g_set.requests = static_cast<int>(frac * 50.0f + 0.5f) * 8;
    else if (ref.row == R_INTERVAL) g_set.interval = 1 + static_cast<int>(frac * 29.0f + 0.5f);
    else return;
    if (g_run.proc) g_changed = true;
}

void ai_panel_text_get(int i, wchar_t* out, int n) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (n > 0) out[0] = 0;
    RowRef ref;
    if (!row_at(i, &ref) || n <= 0) return;
    const std::wstring* t = ref.row == R_MODEL ? &g_set.model[g_set.service]
                            : ref.row == R_SERVER ? &g_set.server[g_set.service]
                            : ref.row == R_FOLDER ? &g_set.folder
                            : ref.row == R_PYTHON ? &g_set.python : nullptr;   // (a key is never handed back)
    if (t) wcsncpy_s(out, static_cast<size_t>(n), t->c_str(), _TRUNCATE);
}

void ai_panel_text(int i, const wchar_t* text) {
    std::lock_guard<std::mutex> lk(g_mx);
    RowRef ref;
    if (!row_at(i, &ref)) return;
    std::wstring t = trimmed(text ? text : L"");
    switch (ref.row) {
        case R_MODEL: g_set.model[g_set.service] = t; break;
        case R_SERVER: g_set.server[g_set.service] = t; break;
        case R_FOLDER: g_set.folder = t; break;
        case R_PYTHON: g_set.python = t; break;
        case R_KEY:
            if (!t.empty()) save_key(service(g_set.service).key_name, t);   // (Enter on nothing keeps the key there is)
            SecureZeroMemory(&t[0], t.size() * sizeof(wchar_t));
            break;
        default: return;
    }
    g_refused.clear();
    if (g_run.proc) g_changed = true;
}

void ai_panel_closed() {
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_loaded) save();
}

void ai_panel_start_saved() {
    std::lock_guard<std::mutex> lk(g_mx);
    load();
    if (!g_set.autostart || g_run.proc) return;
    start();
    if (!g_refused.empty()) log("ai: not started with the game: %ls", g_refused.c_str());
}

// The test channel: "start demo" (the built-in lines, nothing sent), "stop", "check".
bool ai_test(const char* cmd) {
    std::lock_guard<std::mutex> lk(g_mx);
    load();
    if (strncmp(cmd, "start demo", 10) == 0 && (cmd[10] == 0 || cmd[10] == ' ')) {   // [folder]: for this run only
        const int was = g_set.service;
        const std::wstring folder = g_set.folder;
        if (cmd[10] == ' ') {
            wchar_t w[MAX_PATH] = L"";
            MultiByteToWideChar(CP_UTF8, 0, cmd + 11, -1, w, MAX_PATH);
            g_set.folder = w;
        }
        g_set.service = 0;
        start();
        g_set.service = was;
        g_set.folder = folder;
        if (!g_refused.empty()) log("ai: test start refused: %ls", g_refused.c_str());
        return g_refused.empty();
    }
    if (strcmp(cmd, "stop") == 0) { stop(); return true; }
    if (strcmp(cmd, "check") == 0) { check(); return true; }
    return false;
}

}  // namespace trmod
