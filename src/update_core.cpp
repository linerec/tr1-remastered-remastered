#define NOMINMAX
#include "update_core.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>
#pragma comment(lib, "bcrypt.lib")

namespace trmod {
namespace update {
namespace {
namespace fs = std::filesystem;
constexpr uint64_t kMaxFile = 1ull << 30;

struct Handle {
    HANDLE h;
    explicit Handle(HANDLE x) : h(x) {}
    ~Handle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    explicit operator bool() const { return h != INVALID_HANDLE_VALUE; }
};
std::wstring wide(const std::string& s) {                  // list paths are ASCII
    std::wstring w(s.begin(), s.end());
    std::replace(w.begin(), w.end(), L'/', L'\\');
    return w;
}
std::wstring box(const std::wstring& dir) { return dir + L"\\trr_update"; }
bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool folders(const std::wstring& file) {
    std::error_code e;
    fs::create_directories(fs::path(file).parent_path(), e);
    return !e;
}
bool move(const std::wstring& a, const std::wstring& b) {
    if (!folders(b)) return false;
    for (int i = 0;; ++i) {                                // a virus scanner may hold a fresh file for a moment
        if (MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        const DWORD e = GetLastError();
        if (i == 10 || (e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED)) return false;
        Sleep(100);
    }
}
struct Hash {
    BCRYPT_HASH_HANDLE h = nullptr;
    Hash() { if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, nullptr, 0, nullptr, 0, 0)) h = nullptr; }
    ~Hash() { if (h) BCryptDestroyHash(h); }
    Hash(const Hash&) = delete;
    Hash& operator=(const Hash&) = delete;
    bool add(const void* d, size_t n) { return h && !BCryptHashData(h, static_cast<PUCHAR>(const_cast<void*>(d)), ULONG(n), 0); }
    std::string end() {
        unsigned char b[32];
        if (!h || BCryptFinishHash(h, b, 32, 0)) return {};
        std::string s;
        for (const unsigned char c : b) { s += "0123456789abcdef"[c >> 4]; s += "0123456789abcdef"[c & 15]; }
        return s;
    }
};
std::string file_hash(const std::wstring& path, Progress* p) {
    const Handle f(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!f) return {};
    Hash h;
    std::vector<char> b(1u << 20);
    for (DWORD got = 0;;) {
        if (p && p->stop) return {};
        if (!ReadFile(f.h, b.data(), DWORD(b.size()), &got, nullptr)) return {};
        if (!got) return h.end();
        if (!h.add(b.data(), got)) return {};
        if (p) p->done += got;
    }
}
bool size_of(const std::wstring& path, uint64_t& n) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    n = (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    return true;
}
bool write_file(const std::wstring& path, const void* d, size_t n) {
    if (!folders(path)) return false;
    const Handle f(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr));
    DWORD put = 0;
    return f && WriteFile(f.h, d, DWORD(n), &put, nullptr) && put == n && FlushFileBuffers(f.h);
}
bool unpack(const std::vector<char>& from, std::vector<char>& to) {
    using Create = BOOL(WINAPI*)(DWORD, void*, void**);
    using Run = BOOL(WINAPI*)(void*, const void*, size_t, void*, size_t, size_t*);
    using Close = BOOL(WINAPI*)(void*);
    static const HMODULE dll = LoadLibraryExW(L"cabinet.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return false;
    static const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll, "CreateDecompressor")));
    static const auto run = reinterpret_cast<Run>(reinterpret_cast<void*>(GetProcAddress(dll, "Decompress")));
    static const auto close = reinterpret_cast<Close>(reinterpret_cast<void*>(GetProcAddress(dll, "CloseDecompressor")));
    void* h = nullptr;
    if (!create || !run || !close || !create(5, nullptr, &h)) return false;          // LZMS
    size_t got = 0;
    const bool ok = run(h, from.data(), from.size(), to.data(), to.size(), &got) && got == to.size();
    close(h);
    return ok;
}
bool hex64(const std::string& s) {
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}
bool plain_word(const std::string& s) {                    // goes into an address
    return !s.empty() && s.size() < 80 && s[0] != '.' && s.find("..") == std::string::npos &&
           s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") == std::string::npos;
}
bool version_word(const std::string& s) {
    return !s.empty() && s.size() < 24 && s.find_first_not_of("0123456789.") == std::string::npos && s[0] != '.' && s.back() != '.';
}
// No link may lead the update out of the game's folder.
bool linked(const std::wstring& dir, const std::string& path) {
    for (size_t i = path.find('/');; i = path.find('/', i + 1)) {
        const DWORD a = GetFileAttributesW((dir + L"\\" + wide(path.substr(0, i))).c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT)) return true;
        if (i == std::string::npos) return false;
    }
}
bool put_one(const std::wstring& dir, const std::string& path, std::string& why) {
    const std::wstring at = dir + L"\\" + wide(path), fresh = box(dir) + L"\\new\\" + wide(path), old = box(dir) + L"\\old\\" + wide(path);
    if (!folders(old)) { why = "cannot write " + path; return false; }
    // One call where it can be: tomb1.dll must never be missing, and Windows lets a loaded DLL be renamed.
    if (there(at) && ReplaceFileW(at.c_str(), fresh.c_str(), old.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS | REPLACEFILE_IGNORE_ACL_ERRORS, nullptr, nullptr)) return true;
    if (there(at) && !move(at, old)) { why = "in use or protected: " + path; return false; }
    if (move(fresh, at)) return true;
    if (there(old)) move(old, at);
    why = "cannot write " + path;
    return false;
}
// The journal: "to VERSION", then one line a file: "+path" (put) or "-path" (taken away), all written before the first move.
bool take_back(const std::wstring& dir, const std::vector<std::string>& lines) {
    bool ok = true;
    for (size_t i = lines.size(); i-- > 1;) {
        const std::string path = lines[i].substr(1);
        if (!safe_path(path)) continue;
        const std::wstring at = dir + L"\\" + wide(path), old = box(dir) + L"\\old\\" + wide(path), fresh = box(dir) + L"\\new\\" + wide(path);
        if (there(old)) ok = move(old, at) && ok;                                    // there was one before
        else if (lines[i][0] == '+' && !there(fresh) && there(at)) ok = move(at, fresh) && ok;       // it was new, and in place already
    }
    return ok;
}
void clear(const std::wstring& p) { std::error_code e; fs::remove_all(p, e); }
}  // namespace

bool safe_path(const std::string& p) {
    if (p == "tomb1.dll") return true;
    if (p.size() > 180 || p.rfind("trr_", 0) != 0 || p.find('/') == std::string::npos || p.back() == '/') return false;
    if (p.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-/ ()") != std::string::npos) return false;
    std::istringstream in(p);
    static const std::set<std::string> parts = {"trr_home", "trr_city", "trr_films", "trr_video", "trr_quests", "trr_vehicles", "trr_sounds", "trr_shaders", "trr_materials"};
    std::string s;
    for (int n = 0; std::getline(in, s, '/'); ++n) {
        if (s.empty() || s[0] == '.' || s[0] == ' ' || s.back() == '.' || s.back() == ' ') return false;
        if (!n && !parts.count(s)) return false;           // never settings, saves or the game's own folders
    }
    return true;
}

int newer(const std::string& a, const std::string& b) {
    std::istringstream x(a), y(b);
    for (int i = 0; i < 6; ++i) {
        std::string s, t;
        std::getline(x, s, '.');
        std::getline(y, t, '.');
        const int m = atoi(s.c_str()), n = atoi(t.c_str());
        if (m != n) return m > n ? 1 : -1;
    }
    return 0;
}

bool parse(const std::string& text, List& out, std::string& why) {
    out = {};
    const size_t tail = text.rfind("end ");
    if (text.rfind("TRR-UPDATE ", 0) != 0) { why = "not an update list"; return false; }
    if (text.rfind("TRR-UPDATE 1\n", 0) != 0) { why = "this list is for a later updater"; return false; }
    if (tail == std::string::npos || !tail || text[tail - 1] != '\n') { why = "the list is cut off"; return false; }
    Hash h;
    h.add(text.data(), tail);
    if (text.substr(tail) != "end " + h.end() + "\n") { why = "the list is damaged"; return false; }
    std::istringstream in(text.substr(0, tail));
    std::string line;
    std::set<std::string> seen;
    std::getline(in, line);
    // Tabs part the fields.
    for (int row = 2; std::getline(in, line); ++row) {
        std::vector<std::string> f;
        std::istringstream l(line);
        for (std::string s; std::getline(l, s, '\t');) f.push_back(s);
        bool ok = !f.empty();
        if (ok && f[0] == "version") ok = f.size() == 2 && version_word(f[1]), out.version = ok ? f[1] : "";
        else if (ok && f[0] == "note") { if (f.size() > 1) out.note = f[1].substr(0, 300); }
        else if (ok && f[0] == "part") { ok = f.size() == 3 && (f[2] == "-" || safe_path(f[2])); if (ok) out.parts[f[1]] = f[2]; }
        else if (ok && f[0] == "pack") {
            ok = f.size() == 4 && plain_word(f[1]) && plain_word(f[2]);
            if (ok) out.packs.push_back({f[1], f[2], strtoull(f[3].c_str(), nullptr, 10)});
        } else if (ok && f[0] == "file") {
            File x;
            ok = f.size() >= 7 && out.parts.count(f[1]) && safe_path(f[2]) && version_word(f[3]) && hex64(f[5]) && seen.insert(f[2]).second;
            if (ok) {
                x.part = f[1]; x.path = f[2]; x.since = f[3]; x.size = strtoull(f[4].c_str(), nullptr, 10); x.sha = f[5];
                ok = x.size && x.size <= kMaxFile;
                if (f[6] == "plain") x.from = File::Plain;
                else if (f[6] != "-") {
                    ok = ok && f.size() == 10 && (f[6] == "raw" || f[6] == "lzms");
                    if (ok) {
                        x.from = File::Packed; x.lzms = f[6] == "lzms"; x.pack = atoi(f[7].c_str());
                        x.at = strtoull(f[8].c_str(), nullptr, 10); x.stored = strtoull(f[9].c_str(), nullptr, 10);
                        ok = x.pack >= 0 && x.pack < int(out.packs.size()) && x.stored && x.stored <= kMaxFile &&
                             x.at <= out.packs[size_t(x.pack)].size && x.stored <= out.packs[size_t(x.pack)].size - x.at && (x.lzms || x.stored == x.size);
                    }
                }
                if (ok) out.files.push_back(x);
            }
        } else if (ok && f[0] == "gone") { ok = f.size() == 3 && safe_path(f[1]) && f[1] != "tomb1.dll" && version_word(f[2]) && seen.insert(f[1]).second; if (ok) out.gone.push_back({f[1], f[2]}); }
        else if (ok && f[0] == "was") { ok = f.size() == 3 && hex64(f[2]); if (ok) out.was.emplace(f[1], f[2]); }
        if (!ok) { why = "line " + std::to_string(row) + " of the list is wrong"; return false; }
    }
    if (out.version.empty() || out.files.empty()) { why = "the list is empty"; return false; }
    return true;
}

bool has_part(const std::wstring& dir, const List& l, const std::string& part) {
    const auto p = l.parts.find(part);
    return p != l.parts.end() && (p->second == "-" || there(dir + L"\\" + wide(p->second)));
}

Count since(const std::wstring& dir, const List& l, const std::string& mine) {
    Count c;
    for (const File& f : l.files)
        if (newer(f.since, mine) > 0 && has_part(dir, l, f.part)) ++(there(dir + L"\\" + wide(f.path)) ? c.changed : c.added);
    for (const Gone& g : l.gone) c.removed += there(dir + L"\\" + wide(g.path));
    return c;
}

bool plan(const std::wstring& dir, const List& l, Plan& out, Progress& p, std::string& why) {
    out = {};
    uint64_t all = 0, n = 0;
    for (const File& f : l.files) if (size_of(dir + L"\\" + wide(f.path), n)) all += n;
    p.done = 0; p.total = all;
    const auto known = [&](const std::string& path, const std::string& sha) {
        const auto r = l.was.equal_range(path);
        return std::any_of(r.first, r.second, [&](const auto& w) { return w.second == sha; });
    };
    for (const File& f : l.files) {
        if (!has_part(dir, l, f.part)) continue;
        if (linked(dir, f.path)) { why = "a link instead of a file: " + f.path; return false; }
        const std::wstring at = dir + L"\\" + wide(f.path);
        const bool have = size_of(at, n);
        if (have) {
            const std::string h = file_hash(at, &p);
            if (p.stop) { why = "stopped"; return false; }
            if (h.empty()) { why = "cannot read " + f.path; return false; }
            if (h == f.sha) continue;
            if (f.from == File::Nowhere) { out.lacking.push_back(f.path); continue; }
            if (f.path != "tomb1.dll" && !known(f.path, h)) out.yours.push_back(f.path);
        } else if (f.from == File::Nowhere) { out.lacking.push_back(f.path); continue; }
        out.put.push_back(&f);
        out.write += f.size;
        if (f.from == File::Packed) out.fetch += f.stored;
    }
    for (const Gone& g : l.gone) {
        const std::wstring at = dir + L"\\" + wide(g.path);
        if (!size_of(at, n) || linked(dir, g.path)) continue;
        if (known(g.path, file_hash(at, nullptr))) out.remove.push_back(g.path);      // a file the player changed stays
    }
    std::stable_sort(out.put.begin(), out.put.end(), [](const File* a, const File* b) { return (a->path == "tomb1.dll") < (b->path == "tomb1.dll"); });
    return true;
}

bool stage(const std::wstring& dir, const List& l, const Plan& pl, const Fetch& fetch, Progress& p, std::string& why) {
    const std::wstring fresh = box(dir) + L"\\new\\", part = box(dir) + L"\\download.part";
    if (!folders(fresh + L"x")) { why = "cannot write in the game's folder"; return false; }
    ULARGE_INTEGER room{};
    if (GetDiskFreeSpaceExW(box(dir).c_str(), &room, nullptr, nullptr) && room.QuadPart < pl.write + (128ull << 20)) {
        why = "not enough room on the disk: " + std::to_string((pl.write >> 20) + 128) + " MB are needed";
        return false;
    }
    p.done = 0; p.total = pl.fetch ? pl.fetch : pl.write;
    std::vector<const File*> packed;
    for (const File* f : pl.put) {
        const std::wstring to = fresh + wide(f->path);
        uint64_t n = 0;
        if (size_of(to, n) && n == f->size && file_hash(to, nullptr) == f->sha) { p.done += f->from == File::Packed ? f->stored : pl.fetch ? 0 : f->size; continue; }  // from a download that was broken off
        if (f->from == File::Packed) { packed.push_back(f); continue; }
        const std::wstring from = box(dir) + L"\\files\\" + wide(f->path);
        if (!folders(to) || !CopyFileW(from.c_str(), to.c_str(), FALSE)) { why = "missing in the update: " + f->path; return false; }
        SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (file_hash(to, nullptr) != f->sha) { why = "damaged in the update: " + f->path; return false; }
        if (!pl.fetch) p.done += f->size;
        if (p.stop) { why = "stopped"; return false; }
    }
    std::sort(packed.begin(), packed.end(), [](const File* a, const File* b) { return a->pack != b->pack ? a->pack < b->pack : a->at < b->at; });
    for (size_t i = 0; i < packed.size();) {               // neighbours in one go, up to 32 MB
        size_t j = i + 1;
        const uint64_t at = packed[i]->at;
        uint64_t end = at + packed[i]->stored;
        while (j < packed.size() && packed[j]->pack == packed[i]->pack && packed[j]->at < end + 65536 && packed[j]->at + packed[j]->stored - at <= (32ull << 20)) { end = std::max(end, packed[j]->at + packed[j]->stored); ++j; }
        const uint64_t before = p.done;
        for (int go = 0;; ++go) {
            if (!fetch) { why = "this version has no downloads"; return false; }
            if (fetch(l.packs[size_t(packed[i]->pack)], at, end - at, part, p, why)) break;
            if (p.stop) { why = "stopped"; return false; }
            if (go == 2) return false;
            p.done = before;
            Sleep(1000);
        }
        const Handle f(CreateFileW(part.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
        for (; i < j; ++i) {
            const File& x = *packed[i];
            std::vector<char> in(size_t(x.stored)), un;
            LARGE_INTEGER pos;
            pos.QuadPart = LONGLONG(x.at - at);
            DWORD got = 0;
            bool ok = f && SetFilePointerEx(f.h, pos, nullptr, FILE_BEGIN) && ReadFile(f.h, in.data(), DWORD(in.size()), &got, nullptr) && got == in.size();
            if (ok && x.lzms) { un.resize(size_t(x.size)); ok = unpack(in, un); in.swap(un); }
            Hash h;
            if (!ok || !h.add(in.data(), in.size()) || h.end() != x.sha) { why = "damaged on the way: " + x.path; return false; }
            if (!write_file(fresh + wide(x.path), in.data(), in.size())) { why = "cannot write " + x.path; return false; }
        }
    }
    DeleteFileW(part.c_str());
    return true;
}

bool apply(const std::wstring& dir, const List& l, const Plan& pl, std::string& why) {
    const std::wstring journal = box(dir) + L"\\journal", old = box(dir) + L"\\old";
    clear(old);
    if (there(old)) { why = "cannot clear trr_update\\old"; return false; }
    for (const std::string& y : pl.yours) {
        const std::wstring to = box(dir) + L"\\yours\\" + wide(y);
        if (!folders(to) || !CopyFileW((dir + L"\\" + wide(y)).c_str(), to.c_str(), FALSE)) { why = "cannot keep a copy of " + y; return false; }
    }
    std::vector<std::string> lines{"to " + l.version};
    for (const std::string& r : pl.remove) lines.push_back("-" + r);
    for (const File* f : pl.put) lines.push_back("+" + f->path);
    std::string text;
    for (const std::string& s : lines) text += s + "\n";
    text += "whole\n";
    if (!write_file(journal, text.data(), text.size())) { why = "cannot write in trr_update"; return false; }
    bool ok = true;
    for (const std::string& r : pl.remove)
        if (ok && !move(dir + L"\\" + wide(r), old + L"\\" + wide(r))) { why = "in use or protected: " + r; ok = false; }
    for (const File* f : pl.put) ok = ok && put_one(dir, f->path, why);
    if (!ok) {
        if (take_back(dir, lines)) DeleteFileW(journal.c_str());
        else why += "; the old files are in trr_update\\old and go back at the next start";
        return false;
    }
    DeleteFileW(journal.c_str());
    clear(box(dir) + L"\\new");
    drop_local(dir);
    clear(old);                                            // all but the DLL that is running: the next start takes it
    return true;
}

std::string recover(const std::wstring& dir, const std::string& running) {
    const std::wstring b = box(dir), journal = b + L"\\journal";
    if (!there(b)) return {};
    std::string text;
    if (!read_text(journal, text)) { clear(b + L"\\old"); RemoveDirectoryW(b.c_str()); return {}; }
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string s; std::getline(in, s);) if (!s.empty()) lines.push_back(s);
    if (lines.empty() || lines.back() != "whole") {        // broken off before the first move
        DeleteFileW(journal.c_str());
        return "an update was broken off before it began";
    }
    lines.pop_back();
    // tomb1.dll is the last to change: when the new one runs, all is in place.
    if (lines[0] == "to " + running && lines.back() == "+tomb1.dll") {
        DeleteFileW(journal.c_str());
        clear(b + L"\\new"); clear(b + L"\\old");
        return "the update to " + running + " is complete";
    }
    if (!take_back(dir, lines)) return "an update was broken off, and not every old file could be put back; the next start tries again";
    DeleteFileW(journal.c_str());
    return "an update was broken off: the old files are back";
}

bool read_text(const std::wstring& path, std::string& out, size_t limit) {
    uint64_t n = 0;
    if (!size_of(path, n) || !n || n > limit) return false;
    const Handle f(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
    out.resize(size_t(n));
    DWORD got = 0;
    return f && ReadFile(f.h, &out[0], DWORD(n), &got, nullptr) && got == n;
}

void drop_local(const std::wstring& dir) {
    clear(box(dir) + L"\\files");
    DeleteFileW((box(dir) + L"\\trr-update.txt").c_str());
}

}  // namespace update
}  // namespace trmod
