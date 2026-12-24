// Pictures kept once. The films' sets and models share many pictures; what is shipped (laras_home/films/share.py) names them instead of
// holding them. A name stands for one picture with all its sizes: either inside the same file, or trr_films\pictures\NAME.bc7. A picture
// nobody sees from near begins with a smaller size than its neighbours; its missing sizes are made here, softly. The files as the
// builders write them hold everything themselves and are read as ever: this is asked only for the second layout.
// No card and no game here. city_gl.cpp (sets) and film_gl.cpp (models) put the result on the card; test/film_pictures_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace trmod { namespace filmpics {
constexpr uint32_t kTex = 0x32455454, kModel = 2, kFile = 0x43495054;      // city.tex "TTE2"; the fourth number of a model's PICS; "TPIC"
// name: md5 of the file it is or would be. level: its first size is side >> level. at: where its bytes lie in this file, 0: in the shared folder.
struct Row { uint8_t name[16]; uint32_t level, at; };
static_assert(sizeof(Row) == 24, "share.py");
// The program's BC7 reader (model.h). Without one (a viewer) a missing size shows the smaller one's blocks four times over.
inline void (*&reader())(const uint8_t block[16], uint32_t out[16]) { static void (*f)(const uint8_t*, uint32_t*) = nullptr; return f; }

inline size_t blocks(uint32_t side, uint32_t m) { return ((std::max)(1u, side >> m) + 3) / 4; }
inline size_t bytes(uint32_t side, uint32_t m) { return blocks(side, m) * blocks(side, m) * 16; }
inline size_t chain(uint32_t side, uint32_t from, uint32_t mips) { size_t n = 0; for (uint32_t m = from; m < mips; ++m) n += bytes(side, m); return n; }

// One block in BC7's mode 6: two colours with alpha, sixteen steps between them. rgba: r in the low byte, row by row.
inline void press(const uint32_t px[16], uint8_t out[16]) {
    static const int kStep[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    float p[16][4], mean[4] = {}, axis[4] = {}, cov[4][4] = {};
    for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c) { p[i][c] = float(px[i] >> (8 * c) & 255); mean[c] += p[i][c] / 16; }
    for (auto& q : p) for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) cov[a][b] += (q[a] - mean[a]) * (q[b] - mean[b]);
    int most = 0;                                                      // from the channel that changes most: red up while green goes down has no sum
    for (int c = 1; c < 4; ++c) if (cov[c][c] > cov[most][most]) most = c;
    axis[most] = 1;
    for (int turn = 0; turn < 8; ++turn) {
        float v[4] = {}, n = 0;
        for (int a = 0; a < 4; ++a) { for (int b = 0; b < 4; ++b) v[a] += cov[a][b] * axis[b]; n = (std::max)(n, std::fabs(v[a])); }
        if (n < 1e-6f) break;
        for (int a = 0; a < 4; ++a) axis[a] = v[a] / n;
    }
    float len = 0, lo = 0, hi = 0;
    for (float a : axis) len += a * a;
    for (auto& q : p) { float t = 0; for (int c = 0; c < 4; ++c) t += (q[c] - mean[c]) * axis[c] / len; lo = (std::min)(lo, t); hi = (std::max)(hi, t); }
    int end[2][4], low[2];
    for (int e = 0; e < 2; ++e) {
        float best = 1e30f;
        for (int bit = 0; bit < 2; ++bit) {                           // the lowest bit is common to all four of an end
            int q[4]; float err = 0;
            for (int c = 0; c < 4; ++c) {
                const float w = (std::min)((std::max)(mean[c] + axis[c] * (e ? hi : lo), 0.f), 255.f);
                q[c] = (std::min)((std::max)(int((w - float(bit)) * .5f + .5f), 0), 127);
                err += (float(q[c] * 2 + bit) - w) * (float(q[c] * 2 + bit) - w);
            }
            if (err < best) { best = err; memcpy(end[e], q, sizeof q); low[e] = bit; }
        }
    }
    int pick[16];
    for (int i = 0; i < 16; ++i) {
        float best = 1e30f;
        for (int k = 0; k < 16; ++k) {
            float err = 0;
            for (int c = 0; c < 4; ++c) { const int a = end[0][c] * 2 + low[0], b = end[1][c] * 2 + low[1]; const float d = float(((64 - kStep[k]) * a + kStep[k] * b + 32) >> 6) - p[i][c]; err += d * d; }
            if (err < best) { best = err; pick[i] = k; }
        }
    }
    if (pick[0] > 7) {                                                 // the first is written without its highest bit
        std::swap(low[0], low[1]);
        for (int c = 0; c < 4; ++c) std::swap(end[0][c], end[1][c]);
        for (int& k : pick) k = 15 - k;
    }
    memset(out, 0, 16);
    int at = 0;
    const auto put = [&](int v, int bits) { for (int b = 0; b < bits; ++b, ++at) if (v >> b & 1) out[at >> 3] = uint8_t(out[at >> 3] | 1 << (at & 7)); };
    put(64, 7);
    for (int c = 0; c < 4; ++c) for (int e = 0; e < 2; ++e) put(end[e][c], 7);
    put(low[0], 1); put(low[1], 1);
    for (int i = 0; i < 16; ++i) put(pick[i], i ? 4 : 3);
}
// The next larger size: small is w across (a power of two, 4 at least), big twice that. It goes round at the edges, as the pictures do.
inline void larger(const uint8_t* small_, uint32_t w, uint8_t* big) {
    const uint32_t n = w / 4, N = w * 2;
    if (!reader()) {
        for (uint32_t y = 0; y < n * 2; ++y) for (uint32_t x = 0; x < n * 2; ++x) memcpy(big + (size_t(y) * n * 2 + x) * 16, small_ + (size_t(y / 2) * n + x / 2) * 16, 16);
        return;
    }
    std::vector<uint32_t> a(size_t(w) * w);
    for (uint32_t y = 0; y < n; ++y) for (uint32_t x = 0; x < n; ++x) {
        uint32_t px[16];
        reader()(small_ + (size_t(y) * n + x) * 16, px);
        for (uint32_t k = 0; k < 16; ++k) a[size_t(y * 4 + k / 4) * w + x * 4 + k % 4] = px[k];
    }
    for (uint32_t y = 0; y < N; y += 4) for (uint32_t x = 0; x < N; x += 4) {
        uint32_t px[16];
        for (uint32_t k = 0; k < 16; ++k) {                            // each new point lies a quarter of the way to its neighbours
            const uint32_t u = x + k % 4, v = y + k / 4, x0 = u / 2, y0 = v / 2, x1 = (x0 + (u & 1 ? 1 : w - 1)) % w, y1 = (y0 + (v & 1 ? 1 : w - 1)) % w;
            const uint32_t q[4] = {a[size_t(y0) * w + x0], a[size_t(y0) * w + x1], a[size_t(y1) * w + x0], a[size_t(y1) * w + x1]};
            px[k] = 0;
            for (int c = 0; c < 32; c += 8) px[k] |= ((9 * (q[0] >> c & 255) + 3 * (q[1] >> c & 255) + 3 * (q[2] >> c & 255) + (q[3] >> c & 255) + 8) / 16) << c;
        }
        press(px, big + (size_t(y / 4) * (N / 4) + x / 4) * 16);
    }
}

// All pictures of one kind (0 the colours, 1 the surfaces) as the old layout has them: size by size, in each the pictures one after the
// other. rows: those of this kind. here: reads n bytes at a place of the file itself. folder: ...\trr_films\pictures. lost: the names that
// were not to be had; in their place stands a plain grey surface, and the rest is as it should be.
inline bool expand(const Row* rows, uint32_t count, uint32_t side, uint32_t mips, int kind, const std::function<bool(uint32_t at, uint8_t* to, size_t n)>& here,
                   const std::wstring& folder, std::vector<uint8_t>& out, std::string& lost) {
    if (!count || count > 512 || side < 4 || side > 4096 || side & (side - 1) || !mips || mips > 13 || side >> (mips - 1) == 0) return false;
    out.assign(chain(side, 0, mips) * count, 0);
    std::vector<size_t> begins(mips);
    for (uint32_t m = 1; m < mips; ++m) begins[m] = begins[m - 1] + bytes(side, m - 1) * count;
    std::vector<uint8_t> own;
    for (uint32_t k = 0; k < count; ++k) {
        const Row& r = rows[k];
        if (r.level >= mips || side >> r.level < 4) return false;
        const size_t n = chain(side, r.level, mips);
        own.resize(n);
        bool there = false;
        char name[33];
        for (int b = 0; b < 16; ++b) sprintf_s(name + 2 * b, 3, "%02x", r.name[b]);
        if (r.at) there = here(r.at, own.data(), n);
        else {
            FILE* f = nullptr;
            uint32_t h[4] = {};
            if (!_wfopen_s(&f, (folder + L"\\" + std::wstring(name, name + 32) + L".bc7").c_str(), L"rb") && f) {
                there = fread(h, 4, 4, f) == 4 && h[0] == kFile && h[1] == side >> r.level && h[2] == mips - r.level && h[3] == uint32_t(kind) && fread(own.data(), 1, n, f) == n && fgetc(f) == EOF;
                fclose(f);
            }
        }
        if (!there) {
            uint8_t plain[16];
            uint32_t px[16];
            for (uint32_t& p : px) p = kind ? 0xFFC88080u : 0xFF808080u;       // no relief, rather dull; middle grey
            press(px, plain);
            for (size_t b = 0; b < n; b += 16) memcpy(&own[b], plain, 16);
            (lost += lost.empty() ? "" : " ") += name;
        }
        size_t at = 0;
        for (uint32_t m = r.level; m < mips; ++m) { memcpy(&out[begins[m] + bytes(side, m) * k], &own[at], bytes(side, m)); at += bytes(side, m); }
        for (uint32_t m = r.level; m-- > 0;) larger(&out[begins[m + 1] + bytes(side, m + 1) * k], side >> (m + 1), &out[begins[m] + bytes(side, m) * k]);
    }
    return true;
}
} }
