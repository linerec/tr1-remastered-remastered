// Where the parts of our own models are in the live level (src/film_rigs.cpp): a place that counts from a part of something, a rig on its way,
// a rider on it, a second one on the first. The rig is written here: a mast that turns, with an arm and a hook on it.
#include "../src/film_rigs.h"
#include "../src/film_model.h"
#include "../src/film_play.h"
#include "../src/film_stage.h"
#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>

using namespace trmod;
static int g_bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++g_bad; } } while (0)
static bool near_(float a, float b) { return std::fabs(a - b) < .002f; }
static bool at(const films::Pose& p, float x, float y, float z) { const bool ok = p.there && near_(p.p[0], x) && near_(p.p[1], y) && near_(p.p[2], z); if (!ok) printf("   %.3f %.3f %.3f\n", p.p[0], p.p[1], p.p[2]); return ok; }

static std::map<std::string, films::Pose> g_told;
static std::wstring g_folder;
namespace trmod {
void log(const char*, ...) {}
namespace filmplay {
void stands(const std::string& who, const films::Pose& p) { g_told[who] = p; }
films::Pose where(const films::Shot& s, const std::string& who, float ms) { const auto i = g_told.find(who); return i != g_told.end() ? i->second : films::place(s, who, ms); }
}
namespace filmstage { std::wstring folder() { return g_folder; } }
}

template <class T> static void section(std::vector<uint8_t>& head, std::vector<uint8_t>& body, const char* tag, const std::vector<T>& v, size_t base) {
    const uint32_t stride = sizeof(T);
    const uint64_t from = base + body.size(), size = v.size() * sizeof(T);
    head.insert(head.end(), tag, tag + 4);
    for (const auto* p : {reinterpret_cast<const uint8_t*>(&stride)}) head.insert(head.end(), p, p + 4);
    for (const uint64_t* q : {&from, &size}) { const auto* p = reinterpret_cast<const uint8_t*>(q); head.insert(head.end(), p, p + 8); }
    const auto* p = reinterpret_cast<const uint8_t*>(v.data());
    body.insert(body.end(), p, p + size);
}
int main() {
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    g_folder = temp + std::wstring(L"film_rigs_test");
    CreateDirectoryW(g_folder.c_str(), nullptr); CreateDirectoryW((g_folder + L"\\models").c_str(), nullptr);
    const std::wstring file = g_folder + L"\\models\\mast.fmd";
    {
        using namespace filmmodel;
        std::vector<Vertex> v(3); std::vector<uint32_t> i = {0, 1, 2}; std::vector<filmmodel::Part> part(1); std::vector<Material> mat(1); std::vector<Bone> bone(2); std::vector<Spot> spot(1);
        for (auto& q : v) { q = {}; q.w[0] = 255; }
        v[1].p[0] = 1; v[2].p[1] = 1;
        part[0] = {0, 3, 0, 0}; mat[0] = {};
        bone[0] = {-1, {0, 0, 0, 0, 0, 0, 1}, "root"}; bone[1] = {0, {0, 10, 0, 0, 0, 0, 1}, "arm"};            // ten metres up
        spot[0] = {"hook", 1, {0, -2, 5}};                                                                // five metres ahead of it, two below
        std::vector<Clip> clip(1); clip[0] = {}; strcpy_s(clip[0].name, "round"); clip[0].fps = 1; clip[0].frames = 2;
        const float h = std::sqrt(.5f);
        std::vector<Row> rows = {{{0, 0, 0}, {0, 0, 0, 1}}, {{0, 10, 0}, {0, 0, 0, 1}}, {{0, 0, 0}, {0, 0, 0, 1}}, {{0, 10, 0}, {0, h, 0, h}}};       // the arm goes round by a quarter in a second
        std::vector<uint8_t> head, body;
        const size_t base = 16 + 24 * 8;
        section(head, body, "VERT", v, base); section(head, body, "INDX", i, base); section(head, body, "PART", part, base); section(head, body, "MATL", mat, base);
        section(head, body, "BONE", bone, base); section(head, body, "SPOT", spot, base); section(head, body, "CLIP", clip, base); section(head, body, "ROWS", rows, base);
        const uint32_t eight[2] = {8, 0};
        FILE* f = nullptr;
        if (_wfopen_s(&f, file.c_str(), L"wb") || !f) { printf("no temporary file\n"); return 1; }
        fwrite("TRFILM01", 1, 8, f); fwrite(eight, 4, 2, f); fwrite(head.data(), 1, head.size(), f); fwrite(body.data(), 1, body.size(), f);
        fclose(f);
    }
    const films::Film film = films::read("film t\ncast mast own mast\ncast load own mast\ncast lara lara\nset home\nshot 1 1000\npath mast 0 100 5 200 0 > 1 100 5 220 0\nact mast round at 0 blend 0\n"
        "path load in mast.hook 0 0 0 0 0\npath lara in mast.hook 0 1 -1 0 90\ncam 0 mast.hook 2 0 0 -3 0 0 1\n");
    for (const auto& w : film.wrong) { printf("%s\n", w.c_str()); ++g_bad; }
    films::Shot s = film.shots.at(0);
    s.total = 1000;
    film_rigs::tick(s, film.cast, 0);
    CHECK(at(g_told["mast.root"], 100, 5, 200));
    CHECK(at(g_told["mast.hook"], 100, 13, 205));
    CHECK(at(g_told["load.root"], 100, 13, 205));                          // a second one hangs on it
    CHECK(at(g_told["load.hook"], 100, 21, 210));
    films::Pose p = films::place(s, "lara", 0);
    CHECK(p.in == "mast.hook" && film_rigs::ride(p) && p.in.empty() && at(p, 101, 12, 205) && near_(p.yaw, 90));
    film_rigs::tick(s, film.cast, 1000);                                   // twenty metres on, the arm now points east
    CHECK(at(g_told["mast.hook"], 105, 13, 220));
    p = films::place(s, "lara", 1000);
    CHECK(film_rigs::ride(p) && at(p, 105, 12, 219) && near_(std::fabs(p.yaw), 180));
    const films::View v = films::camera(s, 1000, [&](const std::string& who) { return filmplay::where(s, who, 1000); });
    CHECK(near_(v.eye[0], 102) && near_(v.eye[1], 13) && near_(v.eye[2], 220) && v.at[0] > v.eye[0]);       // the lens turns with it
    p = {}; p.there = true; p.in = "mast.nothing";
    CHECK(!film_rigs::ride(p));
    film_rigs::forget();
    DeleteFileW(file.c_str()); RemoveDirectoryW((g_folder + L"\\models").c_str()); RemoveDirectoryW(g_folder.c_str());
    printf("film_rigs_test: %s\n", g_bad ? "FAILED" : "ok");
    return g_bad ? 1 : 0;
}
