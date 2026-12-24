// Remastered item models for the weapon wheel: .TRM reader, BC7 decoder, a small software renderer (see model.h).
//
// .TRM (version 2, layout as the TR123R Blender add-on reads it; checked against GUN_OPTION / SHOTGUN_OPTION / ...):
//   "TRM\x02" | u32 shader count, per shader: u32 type, 16 bytes, 3 x (u32 offset, u32 length) index ranges |
//   u32 texture count, u16 texture ids (TEX\<id>.DDS), pad to 4 | u32 bone count (0 for these items; else the
//   animation block) | u32 index count, u32 vertex count, u16 indices, pad to 4 | 24-byte vertices:
//   float x, y, z; u8 normal x, y, z; u8 texture slot; u8 joints[3]; u8 u; u8 weights[3]; u8 v.
// The textures are DX10 DDS files in BC7 (DXGI 98), 512 x 512 with mips.
#include "model.h"
#include "film_pictures.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace trmod {
namespace {

// ---- BC7 ----

struct ModeInfo { int ns, pb, rb, isb, cb, ab, epb, spb, ib, ib2; };
const ModeInfo kModes[8] = {
    {3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0},
    {2, 6, 0, 0, 7, 0, 1, 0, 2, 0}, {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2},
    {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0},
};

// Two subsets: bit i = the subset of pixel i (row by row).
const uint16_t kPart2[64] = {
    0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00,
    0xFFF0, 0xF000, 0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310, 0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C,
    0x17E8, 0x0FF0, 0x718E, 0x399C, 0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8,
    0x324C, 0x3BDC, 0x6996, 0xC33C, 0x9966, 0x0660, 0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C,
    0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};

const uint8_t kPart3[64][16] = {
    {0, 0, 1, 1, 0, 0, 1, 1, 0, 2, 2, 1, 2, 2, 2, 2}, {0, 0, 0, 1, 0, 0, 1, 1, 2, 2, 1, 1, 2, 2, 2, 1},
    {0, 0, 0, 0, 2, 0, 0, 1, 2, 2, 1, 1, 2, 2, 1, 1}, {0, 2, 2, 2, 0, 0, 2, 2, 0, 0, 1, 1, 0, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 1, 1, 2, 2}, {0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 2, 2, 0, 0, 2, 2},
    {0, 0, 2, 2, 0, 0, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1}, {0, 0, 1, 1, 0, 0, 1, 1, 2, 2, 1, 1, 2, 2, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2}, {0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2},
    {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2}, {0, 0, 1, 2, 0, 0, 1, 2, 0, 0, 1, 2, 0, 0, 1, 2},
    {0, 1, 1, 2, 0, 1, 1, 2, 0, 1, 1, 2, 0, 1, 1, 2}, {0, 1, 2, 2, 0, 1, 2, 2, 0, 1, 2, 2, 0, 1, 2, 2},
    {0, 0, 1, 1, 0, 1, 1, 2, 1, 1, 2, 2, 1, 2, 2, 2}, {0, 0, 1, 1, 2, 0, 0, 1, 2, 2, 0, 0, 2, 2, 2, 0},
    {0, 0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 2, 1, 1, 2, 2}, {0, 1, 1, 1, 0, 0, 1, 1, 2, 0, 0, 1, 2, 2, 0, 0},
    {0, 0, 0, 0, 1, 1, 2, 2, 1, 1, 2, 2, 1, 1, 2, 2}, {0, 0, 2, 2, 0, 0, 2, 2, 0, 0, 2, 2, 1, 1, 1, 1},
    {0, 1, 1, 1, 0, 1, 1, 1, 0, 2, 2, 2, 0, 2, 2, 2}, {0, 0, 0, 1, 0, 0, 0, 1, 2, 2, 2, 1, 2, 2, 2, 1},
    {0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 2, 2, 0, 1, 2, 2}, {0, 0, 0, 0, 1, 1, 0, 0, 2, 2, 1, 0, 2, 2, 1, 0},
    {0, 1, 2, 2, 0, 1, 2, 2, 0, 0, 1, 1, 0, 0, 0, 0}, {0, 0, 1, 2, 0, 0, 1, 2, 1, 1, 2, 2, 2, 2, 2, 2},
    {0, 1, 1, 0, 1, 2, 2, 1, 1, 2, 2, 1, 0, 1, 1, 0}, {0, 0, 0, 0, 0, 1, 1, 0, 1, 2, 2, 1, 1, 2, 2, 1},
    {0, 0, 2, 2, 1, 1, 0, 2, 1, 1, 0, 2, 0, 0, 2, 2}, {0, 1, 1, 0, 0, 1, 1, 0, 2, 0, 0, 2, 2, 2, 2, 2},
    {0, 0, 1, 1, 0, 1, 2, 2, 0, 1, 2, 2, 0, 0, 1, 1}, {0, 0, 0, 0, 2, 0, 0, 0, 2, 2, 1, 1, 2, 2, 2, 1},
    {0, 0, 0, 0, 0, 0, 0, 2, 1, 1, 2, 2, 1, 2, 2, 2}, {0, 2, 2, 2, 0, 0, 2, 2, 0, 0, 1, 2, 0, 0, 1, 1},
    {0, 0, 1, 1, 0, 0, 1, 2, 0, 0, 2, 2, 0, 2, 2, 2}, {0, 1, 2, 0, 0, 1, 2, 0, 0, 1, 2, 0, 0, 1, 2, 0},
    {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0, 0, 0}, {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0},
    {0, 1, 2, 0, 2, 0, 1, 2, 1, 2, 0, 1, 0, 1, 2, 0}, {0, 0, 1, 1, 2, 2, 0, 0, 1, 1, 2, 2, 0, 0, 1, 1},
    {0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0, 0, 0, 1, 1}, {0, 1, 0, 1, 0, 1, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2},
    {0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 2, 1, 2, 1, 2, 1}, {0, 0, 2, 2, 1, 1, 2, 2, 0, 0, 2, 2, 1, 1, 2, 2},
    {0, 0, 2, 2, 0, 0, 1, 1, 0, 0, 2, 2, 0, 0, 1, 1}, {0, 2, 2, 0, 1, 2, 2, 1, 0, 2, 2, 0, 1, 2, 2, 1},
    {0, 1, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 0, 1, 0, 1}, {0, 0, 0, 0, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1, 2, 1},
    {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 2, 2, 2, 2}, {0, 2, 2, 2, 0, 1, 1, 1, 0, 2, 2, 2, 0, 1, 1, 1},
    {0, 0, 0, 2, 1, 1, 1, 2, 0, 0, 0, 2, 1, 1, 1, 2}, {0, 0, 0, 0, 2, 1, 1, 2, 2, 1, 1, 2, 2, 1, 1, 2},
    {0, 2, 2, 2, 0, 1, 1, 1, 0, 1, 1, 1, 0, 2, 2, 2}, {0, 0, 0, 2, 1, 1, 1, 2, 1, 1, 1, 2, 0, 0, 0, 2},
    {0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 2, 2, 2, 2}, {0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 1, 2, 2, 1, 1, 2},
    {0, 1, 1, 0, 0, 1, 1, 0, 2, 2, 2, 2, 2, 2, 2, 2}, {0, 0, 2, 2, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 2, 2},
    {0, 0, 2, 2, 1, 1, 2, 2, 1, 1, 2, 2, 0, 0, 2, 2}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 1, 2},
    {0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 1}, {0, 2, 2, 2, 1, 2, 2, 2, 0, 2, 2, 2, 1, 2, 2, 2},
    {0, 1, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2}, {0, 1, 1, 1, 2, 0, 1, 1, 2, 2, 0, 1, 2, 2, 2, 0},
};

const uint8_t kAnchor2[64] = {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2,  8,  2,  2,  8,
                              8,  15, 2,  8,  2,  2,  8,  8,  2,  2,  15, 15, 6,  8,  2,  8,  15, 15, 2,  8,  2,  2,
                              2,  15, 15, 6,  6,  2,  6,  8,  15, 15, 2,  2,  15, 15, 15, 15, 15, 2,  2,  15};
const uint8_t kAnchor3a[64] = {3, 3,  15, 15, 8,  3,  15, 15, 8,  8,  6,  6,  6,  5,  3,  3,  3,  3,  8,  15, 3,  3,
                               6, 10, 5,  8,  8,  6,  8,  5,  15, 15, 8,  15, 3,  5,  6,  10, 8,  15, 15, 3,  15, 5,
                               15, 15, 15, 15, 3,  15, 5,  5,  5,  8,  5,  10, 5,  10, 8,  13, 15, 12, 3,  3};
const uint8_t kAnchor3b[64] = {15, 8,  8,  3,  15, 15, 3,  8,  15, 15, 15, 15, 15, 15, 15, 8,  15, 8,  15, 3,  15, 8,
                               15, 8,  3,  15, 6,  10, 15, 15, 10, 8,  15, 3,  15, 10, 10, 8,  9,  10, 6,  15, 8,  15,
                               3,  6,  6,  8,  15, 3,  15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3,  15, 15, 8};

const uint8_t kW2[4] = {0, 21, 43, 64};
const uint8_t kW3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
const uint8_t kW4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

const uint8_t* weights(int bits) { return bits == 2 ? kW2 : (bits == 3 ? kW3 : kW4); }

struct BitReader {
    const uint8_t* p;
    int pos;
    uint32_t get(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i, ++pos) v |= static_cast<uint32_t>((p[pos >> 3] >> (pos & 7)) & 1) << i;
        return v;
    }
};

int expand(int v, int bits) {   // bits-wide to 8 bits, top bits repeated below
    v <<= 8 - bits;
    return v | (v >> bits);
}

int interp(int a, int b, int w) { return (a * (64 - w) + b * w + 32) >> 6; }

// ---- TRM / DDS ----

bool read_file(const wchar_t* path, std::vector<uint8_t>* out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    bool ok = n > 0;
    if (ok) {
        out->resize(static_cast<size_t>(n));
        ok = fread(out->data(), 1, out->size(), f) == out->size();
    }
    fclose(f);
    return ok;
}

// One mip of a DX10 BC7 DDS into RGBA8. False for anything else.
bool dds_bc7(const std::vector<uint8_t>& d, int mip, std::vector<uint32_t>* out, int* w_out, int* h_out) {
    if (d.size() < 148 || memcmp(d.data(), "DDS ", 4) != 0 || memcmp(d.data() + 84, "DX10", 4) != 0) return false;
    uint32_t h, w, mips, dxgi;
    memcpy(&h, d.data() + 12, 4);
    memcpy(&w, d.data() + 16, 4);
    memcpy(&mips, d.data() + 28, 4);
    memcpy(&dxgi, d.data() + 128, 4);
    if (dxgi != 98 || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
    if (mips == 0) mips = 1;
    if (mip >= static_cast<int>(mips)) mip = static_cast<int>(mips) - 1;
    size_t off = 148;
    uint32_t mw = w, mh = h;
    for (int k = 0; k < mip; ++k) {
        off += static_cast<size_t>((mw + 3) / 4) * ((mh + 3) / 4) * 16;
        mw = mw > 1 ? mw / 2 : 1;
        mh = mh > 1 ? mh / 2 : 1;
    }
    const uint32_t bw = (mw + 3) / 4, bh = (mh + 3) / 4;
    if (off + static_cast<size_t>(bw) * bh * 16 > d.size()) return false;
    out->assign(static_cast<size_t>(mw) * mh, 0);
    uint32_t px[16];
    for (uint32_t by = 0; by < bh; ++by)
        for (uint32_t bx = 0; bx < bw; ++bx) {
            bc7_block(d.data() + off + (static_cast<size_t>(by) * bw + bx) * 16, px);
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x) {
                    const uint32_t X = bx * 4 + x, Y = by * 4 + y;
                    if (X < mw && Y < mh) (*out)[static_cast<size_t>(Y) * mw + X] = px[y * 4 + x];
                }
        }
    *w_out = static_cast<int>(mw);
    *h_out = static_cast<int>(mh);
    return true;
}

// Texel (bilinear, wrapping) as floats 0..1.
void sample(const ItemModel& m, float u, float v, float* rgba) {
    float fx = u * m.tw - 0.5f, fy = v * m.th - 0.5f;
    const float x0f = std::floor(fx), y0f = std::floor(fy);
    const float ax = fx - x0f, ay = fy - y0f;
    const int x0 = static_cast<int>(x0f), y0 = static_cast<int>(y0f);
    float acc[4] = {0, 0, 0, 0};
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const int x = ((x0 + i) % m.tw + m.tw) % m.tw, y = ((y0 + j) % m.th + m.th) % m.th;
            const uint32_t t = m.tex[static_cast<size_t>(y) * m.tw + x];
            const float wgt = (i ? ax : 1.f - ax) * (j ? ay : 1.f - ay);
            acc[0] += wgt * (t & 0xFF);
            acc[1] += wgt * ((t >> 8) & 0xFF);
            acc[2] += wgt * ((t >> 16) & 0xFF);
            acc[3] += wgt * (t >> 24);
        }
    for (int k = 0; k < 4; ++k) rgba[k] = acc[k] / 255.f;
}

}  // namespace

void bc7_block(const uint8_t block[16], uint32_t out[16]) {
    int mode = 0;
    while (mode < 8 && !(block[0] & (1 << mode))) ++mode;
    if (mode == 8) {
        for (int i = 0; i < 16; ++i) out[i] = 0;
        return;
    }
    const ModeInfo& mi = kModes[mode];
    BitReader b{block, mode + 1};
    const int part = static_cast<int>(b.get(mi.pb));
    const int rot = static_cast<int>(b.get(mi.rb));
    const int isb = static_cast<int>(b.get(mi.isb));
    int ep[3][2][4] = {};
    for (int c = 0; c < 3; ++c)
        for (int s = 0; s < mi.ns; ++s)
            for (int e = 0; e < 2; ++e) ep[s][e][c] = static_cast<int>(b.get(mi.cb));
    if (mi.ab)
        for (int s = 0; s < mi.ns; ++s)
            for (int e = 0; e < 2; ++e) ep[s][e][3] = static_cast<int>(b.get(mi.ab));
    int cbits = mi.cb, abits = mi.ab;
    if (mi.epb) {
        for (int s = 0; s < mi.ns; ++s)
            for (int e = 0; e < 2; ++e) {
                const int p = static_cast<int>(b.get(1));
                for (int c = 0; c < 4; ++c) ep[s][e][c] = (ep[s][e][c] << 1) | p;
            }
        ++cbits;
        if (abits) ++abits;
    } else if (mi.spb) {
        for (int s = 0; s < mi.ns; ++s) {
            const int p = static_cast<int>(b.get(1));
            for (int e = 0; e < 2; ++e)
                for (int c = 0; c < 4; ++c) ep[s][e][c] = (ep[s][e][c] << 1) | p;
        }
        ++cbits;
    }
    for (int s = 0; s < mi.ns; ++s)
        for (int e = 0; e < 2; ++e) {
            for (int c = 0; c < 3; ++c) ep[s][e][c] = expand(ep[s][e][c], cbits);
            ep[s][e][3] = abits ? expand(ep[s][e][3], abits) : 255;
        }
    int subset[16];
    for (int i = 0; i < 16; ++i)
        subset[i] = mi.ns == 1 ? 0 : (mi.ns == 2 ? (kPart2[part] >> i) & 1 : kPart3[part][i]);
    auto anchor = [&](int i) {
        if (i == 0) return true;
        if (mi.ns == 2) return i == kAnchor2[part];
        if (mi.ns == 3) return i == kAnchor3a[part] || i == kAnchor3b[part];
        return false;
    };
    int idx1[16], idx2[16] = {};
    for (int i = 0; i < 16; ++i) idx1[i] = static_cast<int>(b.get(mi.ib - (anchor(i) ? 1 : 0)));
    if (mi.ib2)
        for (int i = 0; i < 16; ++i) idx2[i] = static_cast<int>(b.get(mi.ib2 - (i == 0 ? 1 : 0)));
    for (int i = 0; i < 16; ++i) {
        const int s = subset[i];
        int wc, wa;
        if (!mi.ib2) {
            wc = wa = weights(mi.ib)[idx1[i]];
        } else if (isb == 0) {
            wc = weights(mi.ib)[idx1[i]];
            wa = weights(mi.ib2)[idx2[i]];
        } else {
            wc = weights(mi.ib2)[idx2[i]];
            wa = weights(mi.ib)[idx1[i]];
        }
        int c[4];
        for (int k = 0; k < 3; ++k) c[k] = interp(ep[s][0][k], ep[s][1][k], wc);
        c[3] = interp(ep[s][0][3], ep[s][1][3], wa);
        if (rot) { const int t = c[3]; c[3] = c[rot - 1]; c[rot - 1] = t; }
        out[i] = static_cast<uint32_t>(c[0]) | (static_cast<uint32_t>(c[1]) << 8) | (static_cast<uint32_t>(c[2]) << 16) |
                 (static_cast<uint32_t>(c[3]) << 24);
    }
}
namespace { [[maybe_unused]] const bool kLent = (filmpics::reader() = &bc7_block, true); }       // the films' pictures are read by it too (film_pictures.h)

bool trm_parse(const uint8_t* d, size_t n, ItemModel* m, uint16_t* texture_id) {
    size_t o = 0;
    auto need = [&](size_t k) { return o + k <= n; };
    auto u32 = [&]() { uint32_t v = 0; if (need(4)) memcpy(&v, d + o, 4); o += 4; return v; };
    auto u16 = [&]() { uint16_t v = 0; if (need(2)) memcpy(&v, d + o, 2); o += 2; return v; };
    auto align = [&]() { o = (o + 3) & ~static_cast<size_t>(3); };
    if (n < 8 || memcmp(d, "TRM\x02", 4) != 0) return false;
    o = 4;
    const uint32_t nsh = u32();
    if (nsh > 64) return false;
    o += static_cast<size_t>(nsh) * 44;
    const uint32_t ntex = u32();
    if (ntex > 64 || !need(ntex * 2)) return false;
    *texture_id = ntex ? u16() : 0;
    o += ntex > 1 ? (ntex - 1) * 2 : 0;
    align();
    const uint32_t nbones = u32();
    if (nbones) {   // an animation block (not on the inventory items; skipped like the add-on does)
        o += 48ull * nbones;
        const uint32_t n2 = u32(); o += 8ull * n2;
        const uint32_t n3 = u32(); o += 4ull * n3;
        const uint32_t n4 = u16(); u16();
        o += 48ull * n3 * n4;
    }
    const uint32_t ni = u32(), nv = u32();
    if (ni == 0 || nv == 0 || ni > 3000000 || nv > 1000000 || !need(ni * 2ull)) return false;
    m->idx.resize(ni);
    memcpy(m->idx.data(), d + o, ni * 2ull);
    o += ni * 2ull;
    align();
    if (!need(nv * 24ull)) return false;
    m->pos.resize(nv * 3ull);
    m->nrm.resize(nv * 3ull);
    m->uv.resize(nv * 2ull);
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (uint32_t i = 0; i < nv; ++i) {
        const uint8_t* v = d + o + i * 24ull;
        float p[3];
        memcpy(p, v, 12);
        float nx = v[12] / 127.5f - 1.f, ny = v[13] / 127.5f - 1.f, nz = v[14] / 127.5f - 1.f;
        const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len > 1e-4f) { nx /= len; ny /= len; nz /= len; }
        for (int k = 0; k < 3; ++k) {
            m->pos[i * 3 + k] = p[k];
            if (p[k] < lo[k]) lo[k] = p[k];
            if (p[k] > hi[k]) hi[k] = p[k];
        }
        m->nrm[i * 3] = nx; m->nrm[i * 3 + 1] = ny; m->nrm[i * 3 + 2] = nz;
        m->uv[i * 2] = v[19] / 255.f;
        m->uv[i * 2 + 1] = v[23] / 255.f;
    }
    for (uint32_t i = 0; i < ni; ++i)
        if (m->idx[i] >= nv) return false;
    float r2 = 0.f;
    for (int k = 0; k < 3; ++k) {
        m->centre[k] = (lo[k] + hi[k]) * 0.5f;
        r2 += (hi[k] - lo[k]) * (hi[k] - lo[k]) * 0.25f;
    }
    m->radius = r2 > 0.f ? std::sqrt(r2) : 1.f;
    return true;
}

bool dds_bc7_file(const wchar_t* path, int mip, std::vector<uint32_t>* out, int* w, int* h) {
    std::vector<uint8_t> data;
    return read_file(path, &data) && dds_bc7(data, mip, out, w, h);
}

bool model_load(const wchar_t* game_dir, const wchar_t* name, int mip, ItemModel* out) {
    wchar_t path[MAX_PATH];
    std::vector<uint8_t> data;
    swprintf_s(path, L"%s\\ITEM\\%s.TRM", game_dir, name);
    uint16_t tex_id = 0;
    if (!read_file(path, &data) || !trm_parse(data.data(), data.size(), out, &tex_id)) return false;
    swprintf_s(path, L"%s\\TEX\\%u.DDS", game_dir, static_cast<unsigned>(tex_id));
    if (!read_file(path, &data) || !dds_bc7(data, mip, &out->tex, &out->tw, &out->th)) {
        out->tex.assign(1, 0xFFB0B0B0u);   // no texture: plain grey
        out->tw = out->th = 1;
    }
    return true;
}

void model_render(const ItemModel& m, float yaw, float pitch, float roll, int size, uint32_t* out) {
    const int S = size * 2;
    std::vector<float> depth(static_cast<size_t>(S) * S, 1e30f);
    std::vector<float> col(static_cast<size_t>(S) * S * 3, 0.f);
    std::vector<uint8_t> hit(static_cast<size_t>(S) * S, 0);
    // rotation: yaw about y, then pitch about x, then roll about z
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const float cr = std::cos(roll), sr = std::sin(roll);
    auto rotate = [&](const float* v, float* o) {
        const float x1 = cy * v[0] + sy * v[2], z1 = -sy * v[0] + cy * v[2], y1 = v[1];
        const float y2 = cp * y1 - sp * z1, z2 = sp * y1 + cp * z1;
        o[0] = cr * x1 - sr * y2;
        o[1] = sr * x1 + cr * y2;
        o[2] = z2;
    };
    const size_t nv = m.pos.size() / 3;
    std::vector<float> sx(nv), sy_(nv), sz(nv), shade(nv);
    const float scale = S * 0.5f / m.radius;
    const float lx = -0.45f, ly = -0.65f, lz = -0.61f;   // towards the light: upper left, in front
    for (size_t i = 0; i < nv; ++i) {
        const float v[3] = {m.pos[i * 3] - m.centre[0], m.pos[i * 3 + 1] - m.centre[1], m.pos[i * 3 + 2] - m.centre[2]};
        float r[3], n[3];
        rotate(v, r);
        rotate(&m.nrm[i * 3], n);
        sx[i] = S * 0.5f + r[0] * scale;
        sy_[i] = S * 0.5f + r[1] * scale;
        sz[i] = r[2];
        const float d = n[0] * lx + n[1] * ly + n[2] * lz;
        shade[i] = 0.62f + 0.85f * std::fabs(d);   // both sides lit (no culling); bright, so dark guns read on the wheel
    }
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
        const int a = m.idx[t], b = m.idx[t + 1], c = m.idx[t + 2];
        const float area = (sx[b] - sx[a]) * (sy_[c] - sy_[a]) - (sx[c] - sx[a]) * (sy_[b] - sy_[a]);
        if (std::fabs(area) < 1e-6f) continue;
        const float inv = 1.f / area;
        int x0 = static_cast<int>(std::floor(fminf(sx[a], fminf(sx[b], sx[c])))), x1 = static_cast<int>(std::ceil(fmaxf(sx[a], fmaxf(sx[b], sx[c]))));
        int y0 = static_cast<int>(std::floor(fminf(sy_[a], fminf(sy_[b], sy_[c])))), y1 = static_cast<int>(std::ceil(fmaxf(sy_[a], fmaxf(sy_[b], sy_[c]))));
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > S - 1) x1 = S - 1;
        if (y1 > S - 1) y1 = S - 1;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = x + 0.5f, py = y + 0.5f;
                const float w0 = ((sx[b] - px) * (sy_[c] - py) - (sx[c] - px) * (sy_[b] - py)) * inv;
                const float w1 = ((sx[c] - px) * (sy_[a] - py) - (sx[a] - px) * (sy_[c] - py)) * inv;
                const float w2 = 1.f - w0 - w1;
                if (w0 < 0.f || w1 < 0.f || w2 < 0.f) continue;
                const float z = w0 * sz[a] + w1 * sz[b] + w2 * sz[c];
                const size_t k = static_cast<size_t>(y) * S + x;
                if (z >= depth[k]) continue;
                const float u = w0 * m.uv[a * 2] + w1 * m.uv[b * 2] + w2 * m.uv[c * 2];
                const float v = w0 * m.uv[a * 2 + 1] + w1 * m.uv[b * 2 + 1] + w2 * m.uv[c * 2 + 1];
                float tc[4];
                sample(m, u, v, tc);
                if (tc[3] < 0.4f) continue;   // cut-out parts of the texture
                const float l = w0 * shade[a] + w1 * shade[b] + w2 * shade[c];
                depth[k] = z;
                col[k * 3] = fminf(1.f, tc[0] * l);
                col[k * 3 + 1] = fminf(1.f, tc[1] * l);
                col[k * 3 + 2] = fminf(1.f, tc[2] * l);
                hit[k] = 1;
            }
    }
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float r = 0, g = 0, bl = 0;
            int n = 0;
            for (int j = 0; j < 2; ++j)
                for (int i = 0; i < 2; ++i) {
                    const size_t k = static_cast<size_t>(y * 2 + j) * S + (x * 2 + i);
                    if (!hit[k]) continue;
                    r += col[k * 3];
                    g += col[k * 3 + 1];
                    bl += col[k * 3 + 2];
                    ++n;
                }
            // premultiplied: the colour sums over the 4 samples, the alpha is the covered share
            const uint32_t A = static_cast<uint32_t>(n * 255 / 4);
            const uint32_t R = static_cast<uint32_t>(r * 255.f / 4.f + 0.5f), G = static_cast<uint32_t>(g * 255.f / 4.f + 0.5f),
                           B = static_cast<uint32_t>(bl * 255.f / 4.f + 0.5f);
            out[y * size + x] = B | (G << 8) | (R << 16) | (A << 24);
        }
}

}  // namespace trmod
