// An update over an installed version: files put, changed and taken away, the player's own kept, and a stop at any point
// leaves one whole version.
#define NOMINMAX
#include "../src/update_core.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
using namespace trmod::update;
namespace fs = std::filesystem;
static int bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++bad; } } while (0)

static std::string sha(const std::string& s) {
    unsigned char h[32];
    BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())), ULONG(s.size()), h, 32);
    std::string o;
    char b[3];
    for (const unsigned char c : h) { sprintf_s(b, "%02x", c); o += b; }
    return o;
}
static void put(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
static std::string got(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return f ? s.str() : "(none)"; }
static std::string seal(const std::string& s) { return s + "end " + sha(s) + "\n"; }
static std::string file(const char* part, const char* path, const char* since, const std::string& data, const std::string& from) {
    return std::string("file\t") + part + "\t" + path + "\t" + since + "\t" + std::to_string(data.size()) + "\t" + sha(data) + "\t" + from + "\n";
}

int main() {
    std::string why;
    CHECK(safe_path("tomb1.dll") && safe_path("trr_city/a/b.trc") && safe_path("trr_films/sets/a b (2)/c.tex"));
    for (const char* p : {"", "trr.ini", "tomb1_orig.dll", "DATA/GYM.PHD", "../a", "trr_city", "trr_city/", "trr_city/../../a", "trr_city//a", "trr_city/a.", "trr_city\\a", "C:/a",
                          "/trr_city/a", "trr_city/a:b", "trr_map/a", "trr_update/journal", "trr_city/.a"}) CHECK(!safe_path(p));
    CHECK(newer("4.0.1", "4.0.0") > 0 && newer("4.0.10", "4.0.9") > 0 && newer("4.1", "4.0.9") > 0 && newer("4.0", "4.0.0") == 0 && newer("3.9.9", "4.0") < 0);

    wchar_t tmp[MAX_PATH], me[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const fs::path d = fs::path(tmp) / (L"trr_update_test_" + std::to_wstring(GetCurrentProcessId()));
    fs::remove_all(d);
    GetSystemDirectoryW(me, MAX_PATH);
    const std::string dll = got(fs::path(me) / L"version.dll");
    const auto fresh = [&] {
        std::error_code e;
        for (const char* s : {"trr_city", "trr_home", "trr_update"}) fs::remove_all(d / s, e);
        put(d / "trr_home/home.recipe", "recipe");
        put(d / "trr_city/same", "same"); put(d / "trr_city/changed", "old"); put(d / "trr_city/mine", "the player's"); put(d / "trr_city/gone", "gone");
        put(d / "trr_city/gone_mine", "the player's too"); put(d / "trr.ini", "settings");
    };
    const std::string head = "TRR-UPDATE 1\nversion\t4.0.1\nnote\tA note.\npart\tmod\t-\npart\thome\ttrr_home/home.recipe\npart\tfilms\ttrr_films/a.film\npack\t4.0.1\tTRR-4.0.1.pack\t14\n";
    const std::string text = seal(head + file("mod", "tomb1.dll", "4.0.1", "new dll", "raw\t0\t0\t7") + file("home", "trr_city/same", "4.0.0", "same", "-") +
        file("home", "trr_city/changed", "4.0.1", "new", "raw\t0\t7\t3") + file("home", "trr_city/mine", "4.0.1", "ours", "raw\t0\t10\t4") + file("home", "trr_city/deep/new", "4.0.1", "new", "raw\t0\t7\t3") +
        file("films", "trr_films/a.film", "4.0.1", "new", "raw\t0\t7\t3") +
        "gone\ttrr_city/gone\t4.0.1\ngone\ttrr_city/gone_mine\t4.0.1\nwas\ttrr_city/changed\t" + sha("old") + "\nwas\ttrr_city/gone\t" + sha("gone") + "\nwas\ttrr_city/gone_mine\t" + sha("x") + "\nlater\tunknown\n");
    List l, x;
    CHECK(parse(text, l, why) && l.files.size() == 6 && l.version == "4.0.1" && l.note == "A note.");
    CHECK(!parse(text.substr(0, text.size() / 2), x, why));
    { std::string t = text; t[60] ^= 1; CHECK(!parse(t, x, why)); }
    CHECK(!parse(seal("TRR-UPDATE 2\nversion\t9\n"), x, why) && why.find("later") != std::string::npos);
    CHECK(!parse(seal(head + file("mod", "DATA/GYM.PHD", "4.0.1", "a", "-")), x, why));
    CHECK(!parse(seal(head + file("mod", "tomb1.dll", "4.0.1", "new dll", "raw\t0\t9\t7")), x, why));       // past the end of the pack
    CHECK(!parse(seal(head + "gone\ttomb1.dll\t4.0.1\n"), x, why));

    const std::string pack = "new dllnewours";
    int calls = 0, fail = 0;
    const Fetch net = [&](const Pack& k, uint64_t at, uint64_t n, const std::wstring& to, Progress& p, std::string& w) {
        ++calls;
        CHECK(k.name == "TRR-4.0.1.pack");
        if (fail-- > 0) { w = "lost"; return false; }
        put(to, pack.substr(size_t(at), size_t(n)));
        p.done += n;
        return true;
    };
    Progress p;
    Plan pl;
    // The DLL that runs is replaced too: here a real one, loaded from the folder.
    fresh(); put(d / "tomb1.dll", dll);
    const HMODULE runs = LoadLibraryW((d / "tomb1.dll").c_str());
    CHECK(runs != nullptr);
    const Count c = since(d, l, "4.0.0");
    CHECK(c.added == 1 && c.changed == 3 && c.removed == 2);
    CHECK(plan(d, l, pl, p, why) && pl.put.size() == 4 && pl.put.back()->path == "tomb1.dll" && pl.remove == std::vector<std::string>{"trr_city/gone"});
    CHECK(pl.yours == std::vector<std::string>{"trr_city/mine"} && pl.lacking.empty());
    fail = 1;                                              // the first try fails, the second goes through, in one piece
    CHECK(stage(d, l, pl, net, p, why) && calls == 2 && got(d / "trr_city/changed") == "old");
    calls = 0;
    CHECK(stage(d, l, pl, net, p, why) && calls == 0);     // what is here already is not fetched again
    CHECK(apply(d, l, pl, why));
    if (bad) printf("why: %s\n", why.c_str());
    CHECK(got(d / "tomb1.dll") == "new dll" && got(d / "trr_city/changed") == "new" && got(d / "trr_city/mine") == "ours" && got(d / "trr_city/deep/new") == "new");
    CHECK(!fs::exists(d / "trr_city/gone") && got(d / "trr_city/gone_mine") == "the player's too" && got(d / "trr_update/yours/trr_city/mine") == "the player's");
    CHECK(!fs::exists(d / "trr_films") && got(d / "trr.ini") == "settings" && !fs::exists(d / "trr_update/journal"));
    CHECK(plan(d, l, pl, p, why) && pl.put.empty() && pl.remove.empty());
    if (runs) FreeLibrary(runs);
    CHECK(recover(d, "4.0.1").empty() && !fs::exists(d / "trr_update/old"));

    // A file that is held: everything goes back.
    fresh(); put(d / "tomb1.dll", "old dll");
    CHECK(plan(d, l, pl, p, why) && stage(d, l, pl, net, p, why));
    HANDLE h = CreateFileW((d / "tomb1.dll").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(!apply(d, l, pl, why) && why.find("tomb1.dll") != std::string::npos);
    CloseHandle(h);
    const auto whole_old = [&] {
        return got(d / "tomb1.dll") == "old dll" && got(d / "trr_city/changed") == "old" && got(d / "trr_city/mine") == "the player's" && got(d / "trr_city/gone") == "gone" && !fs::exists(d / "trr_city/deep/new") &&
               !fs::exists(d / "trr_update/journal");
    };
    CHECK(whole_old());

    // The power goes after n moves: the next start puts the old version back.
    const std::string journal = "to 4.0.1\n-trr_city/gone\n+trr_city/changed\n+trr_city/mine\n+trr_city/deep/new\n+tomb1.dll\nwhole\n";
    for (int n = 0; n < 5; ++n) {
        fresh(); put(d / "tomb1.dll", "old dll");
        CHECK(plan(d, l, pl, p, why) && stage(d, l, pl, net, p, why));
        put(d / "trr_update/journal", journal);
        const fs::path o = d / "trr_update/old", w = d / "trr_update/new";
        const auto swap = [&](const char* f) { if (fs::exists(d / f)) { fs::create_directories((o / f).parent_path()); fs::rename(d / f, o / f); } if (fs::exists(w / f)) { fs::create_directories((d / f).parent_path()); fs::rename(w / f, d / f); } };
        const char* const order[] = {"trr_city/gone", "trr_city/changed", "trr_city/mine", "trr_city/deep/new"};
        for (int i = 0; i < n; ++i) swap(order[i]);
        CHECK(recover(d, "4.0.0").find("old files are back") != std::string::npos && whole_old());
    }
    // It went after the last move: the new version runs and finishes.
    put(d / "trr_update/journal", journal);
    CHECK(recover(d, "4.0.1").find("complete") != std::string::npos && !fs::exists(d / "trr_update/journal"));
    put(d / "trr_update/journal", journal.substr(0, 30));
    CHECK(recover(d, "4.0.0").find("before it began") != std::string::npos);

    // From plain files beside the list; a damaged one stops it before anything has moved.
    const std::string flat = seal("TRR-UPDATE 1\nversion\t4.0.1\npart\tmod\t-\n" + file("mod", "tomb1.dll", "4.0.1", "new dll", "plain"));
    fresh(); put(d / "tomb1.dll", "old dll");
    put(d / "trr_update/trr-update.txt", flat); put(d / "trr_update/files/tomb1.dll", "new dlx");
    CHECK(parse(flat, l, why) && plan(d, l, pl, p, why) && !stage(d, l, pl, {}, p, why) && got(d / "tomb1.dll") == "old dll");
    put(d / "trr_update/files/tomb1.dll", "new dll");
    CHECK(stage(d, l, pl, {}, p, why) && apply(d, l, pl, why) && got(d / "tomb1.dll") == "new dll" && !fs::exists(d / "trr_update/files"));
    std::error_code e;
    fs::remove_all(d, e);
    printf(bad ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", bad);
    return bad != 0;
}
