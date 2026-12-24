// Offline test for src/film_pictures.h: pictures kept once come back as they were; a name that is not to be had leaves the others alone;
// the larger sizes of a picture that begins smaller are soft and of the right colour.
#include "../src/film_pictures.h"
#include "../src/model.h"
#include <cstdlib>
#include <windows.h>
#include <direct.h>
using namespace trmod;
static int bad = 0;
static void check(bool ok, const char* what) { if (!ok) ++bad; printf("%s %s\n", ok ? "ok  " : "BAD ", what); }
static std::vector<uint8_t> picture(uint32_t side, uint32_t from, uint32_t mips, unsigned seed) {      // all sizes, any bytes
    std::vector<uint8_t> v(filmpics::chain(side, from, mips));
    for (auto& b : v) { seed = seed * 1103515245u + 12345u; b = uint8_t(seed >> 16); }
    return v;
}
static filmpics::Row row(uint8_t name, uint32_t level, uint32_t at) { filmpics::Row r = {}; memset(r.name, name, 16); r.level = level; r.at = at; return r; }
static void shared(const std::wstring& folder, uint8_t name, uint32_t side, uint32_t mips, uint32_t kind, const std::vector<uint8_t>& data) {
    wchar_t n[40]; for (int i = 0; i < 16; ++i) swprintf_s(n + 2 * i, 3, L"%02x", name);
    FILE* f = nullptr; _wfopen_s(&f, (folder + L"\\" + n + L".bc7").c_str(), L"wb");
    const uint32_t h[4] = {filmpics::kFile, side, mips, kind}; fwrite(h, 4, 4, f); fwrite(data.data(), 1, data.size(), f); fclose(f);
}
int main() {
    check(filmpics::reader() == &bc7_block, "the program's own reader is there by itself");
    const std::wstring folder = L"build\\film_pictures_test"; CreateDirectoryW(L"build", nullptr); CreateDirectoryW(folder.c_str(), nullptr);
    const uint32_t side = 64, mips = 7;
    const auto a = picture(side, 0, mips, 1), b = picture(side, 0, mips, 2), c = picture(side, 0, mips, 3);
    shared(folder, 0xAA, side, mips, 0, a);
    std::vector<uint8_t> file(100); file.insert(file.end(), b.begin(), b.end());
    const auto here = [&](uint32_t at, uint8_t* to, size_t n) { if (at + n > file.size()) return false; memcpy(to, &file[at], n); return true; };
    const filmpics::Row three[3] = {row(0xAA, 0, 0), row(0xBB, 0, 100), row(0xAA, 0, 0)};
    std::vector<uint8_t> out; std::string lost;
    check(filmpics::expand(three, 3, side, mips, 0, here, folder, out, lost) && lost.empty(), "one shared twice, one of its own");
    bool same = out.size() == 3 * a.size(); size_t at = 0, in = 0;
    for (uint32_t m = 0; m < mips && same; ++m) { const size_t n = filmpics::bytes(side, m); same = !memcmp(&out[at], &a[in], n) && !memcmp(&out[at + n], &b[in], n) && !memcmp(&out[at + 2 * n], &a[in], n); at += 3 * n; in += n; }
    check(same, "size by size, as the old layout has them");
    // ---- what is missing, damaged, of the other kind
    const filmpics::Row two[2] = {row(0xCC, 0, 0), row(0xBB, 0, 100)};
    lost.clear(); check(filmpics::expand(two, 2, side, mips, 0, here, folder, out, lost) && lost == std::string(32, 'c'), "a name that is nowhere is told");
    uint32_t px[16]; bc7_block(out.data(), px); check(std::abs(int(px[5] & 255) - 128) <= 1 && (px[5] >> 24) >= 254, "and stands there in grey");
    check(!memcmp(&out[filmpics::bytes(side, 0)], b.data(), filmpics::bytes(side, 0)), "its neighbour is as it should be");
    lost.clear(); check(filmpics::expand(three, 1, side, mips, 1, here, folder, out, lost) && !lost.empty(), "a colour is no surface");
    lost.clear(); check(filmpics::expand(three, 1, side * 2, mips + 1, 0, here, folder, out, lost) && !lost.empty(), "nor is one of another size taken");
    { std::vector<uint8_t> cut(a.begin(), a.end() - 16); shared(folder, 0xDD, side, mips, 0, cut); const filmpics::Row d = row(0xDD, 0, 0); lost.clear(); check(filmpics::expand(&d, 1, side, mips, 0, here, folder, out, lost) && !lost.empty(), "nor one that is cut short"); }
    const filmpics::Row wild = row(0xBB, 0, 4000000000u); lost.clear(); check(filmpics::expand(&wild, 1, side, mips, 0, here, folder, out, lost) && !lost.empty(), "a place outside the file is no place");
    check(!filmpics::expand(three, 3, 60, mips, 0, here, folder, out, lost) && !filmpics::expand(three, 0, side, mips, 0, here, folder, out, lost) && !filmpics::expand(three, 3, side, 9, 0, here, folder, out, lost), "a head that cannot be is refused");
    const filmpics::Row deep = row(0xAA, 6, 0); check(!filmpics::expand(&deep, 1, side, mips, 0, here, folder, out, lost), "nor may a picture begin with less than a block");
    // ---- a block of our own, read by the program
    int worst = 0;
    for (int t = 0; t < 400; ++t) {
        uint32_t want[16], got[16]; uint8_t block[16]; const int r0 = rand() % 256, r1 = rand() % 256, g0 = rand() % 256, a0 = rand() % 256;
        for (int i = 0; i < 16; ++i) { const int k = i % 4 + i / 4, r = r0 + (r1 - r0) * k / 6, g = g0 + (255 - g0) * k / 6; want[i] = uint32_t(r) | uint32_t(g) << 8 | uint32_t(r0) << 16 | uint32_t(a0) << 24; }
        filmpics::press(want, block); bc7_block(block, got);
        for (int i = 0; i < 16; ++i) for (int s = 0; s < 32; s += 8) worst = (std::max)(worst, std::abs(int(want[i] >> s & 255) - int(got[i] >> s & 255)));
    }
    printf("     worst step of a slope %d of 255\n", worst); check(worst <= 9, "a slope between two colours is kept");
    // ---- a picture that begins two sizes smaller: a soft wave
    const uint32_t s2 = 16; std::vector<uint8_t> small_(filmpics::chain(side, 2, mips));
    const auto wave = [](float x) { return int(128 + 90 * std::sin(x * 6.2831853f)); };
    for (uint32_t y = 0; y < s2; y += 4) for (uint32_t x = 0; x < s2; x += 4) { uint32_t q[16]; for (uint32_t k = 0; k < 16; ++k) q[k] = uint32_t(wave((float(x + k % 4) + .5f) / s2)) * 0x010101u | 0xFF000000u; filmpics::press(q, &small_[(y * s2 / 4 + x) / 4 * 16]); }
    file.assign(16, 0); file.insert(file.end(), small_.begin(), small_.end());
    const filmpics::Row far_ = row(0xEE, 2, 16); lost.clear();
    check(filmpics::expand(&far_, 1, side, mips, 0, here, folder, out, lost) && lost.empty(), "a picture may begin smaller");
    worst = 0;
    for (uint32_t y = 0; y < side; y += 4) for (uint32_t x = 0; x < side; x += 4) { uint32_t q[16]; bc7_block(&out[(y * side / 4 + x) / 4 * 16], q); for (uint32_t k = 0; k < 16; ++k) worst = (std::max)(worst, std::abs(int(q[k] & 255) - wave((float(x + k % 4) + .5f) / side))); }
    printf("     worst point of the wave made four times as large: %d of 255\n", worst); check(worst <= 16, "its larger sizes are the same picture, softer; round the edge too");
    check(!memcmp(&out[filmpics::bytes(side, 0) + filmpics::bytes(side, 1)], small_.data(), small_.size()), "and from its own size on nothing is touched");
    for (const wchar_t* n : {L"aa", L"dd"}) { std::wstring p = folder + L"\\"; for (int i = 0; i < 16; ++i) p += n; DeleteFileW((p + L".bc7").c_str()); }
    RemoveDirectoryW(folder.c_str());
    printf("RESULT: %s\n", bad ? "FAILED" : "ALL PASS");
    return bad != 0;
}
