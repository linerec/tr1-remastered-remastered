// Offline test for model.cpp: a hand-made BC7 block (mode 6), a tiny .TRM in memory, and the software renderer's coverage.
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/model.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

// Little-endian bit writer for a 128-bit BC7 block.
struct Bits {
    uint8_t b[16] = {};
    int pos = 0;
    void put(uint32_t v, int n) {
        for (int i = 0; i < n; ++i, ++pos)
            if ((v >> i) & 1) b[pos >> 3] |= static_cast<uint8_t>(1 << (pos & 7));
    }
};

template <class T> static void add(std::vector<uint8_t>& v, T x) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&x);
    v.insert(v.end(), p, p + sizeof(T));
}

int main() {
    printf("1. BC7 mode 6\n");
    {
        Bits w;
        w.put(1u << 6, 7);                // mode 6
        w.put(0, 7); w.put(127, 7);       // R0, R1
        w.put(64, 7); w.put(64, 7);       // G0, G1
        w.put(127, 7); w.put(0, 7);       // B0, B1
        w.put(127, 7); w.put(127, 7);     // A0, A1
        w.put(0, 1); w.put(1, 1);         // p-bits of endpoint 0 and 1
        w.put(0, 3);                      // pixel 0 (anchor: 3 bits)
        for (int i = 1; i < 16; ++i) w.put(static_cast<uint32_t>(i), 4);
        check(w.pos == 128, "the block is exactly 128 bits");
        uint32_t px[16];
        bc7_block(w.b, px);
        auto R = [&](int i) { return static_cast<int>(px[i] & 0xFF); };
        auto G = [&](int i) { return static_cast<int>((px[i] >> 8) & 0xFF); };
        auto B = [&](int i) { return static_cast<int>((px[i] >> 16) & 0xFF); };
        auto A = [&](int i) { return static_cast<int>(px[i] >> 24); };
        check(R(0) == 0 && R(15) == 255, "red: endpoint 0 (0) at pixel 0, endpoint 1 (255 with its p-bit) at pixel 15");
        check(R(8) == (255 * 34 + 32) / 64, "pixel 8: weight 34 of 64");
        check(B(0) == 254 && B(15) == 1, "blue the other way round (254 -> 1)");
        check(G(0) == 128 && G(15) == 129, "green: the p-bits make 128 and 129");
        check(A(0) == 254 && A(15) == 255, "alpha 254 -> 255");
        uint8_t zero[16] = {};
        bc7_block(zero, px);
        check(px[0] == 0 && px[15] == 0, "a block without a mode bit decodes to transparent black");
    }

    printf("2. .TRM from memory\n");
    std::vector<uint8_t> trm = {'T', 'R', 'M', 2};
    add<uint32_t>(trm, 0);         // shaders
    add<uint32_t>(trm, 1);         // textures
    add<uint16_t>(trm, 5021);
    add<uint16_t>(trm, 0);         // pad to 4
    add<uint32_t>(trm, 0);         // no bones
    add<uint32_t>(trm, 6);         // indices
    add<uint32_t>(trm, 4);         // vertices
    const uint16_t indices[] = {0, 1, 2, 0, 2, 3};
    for (uint16_t i : indices) add<uint16_t>(trm, i);
    const float quad[4][3] = {{-10, -10, 0}, {10, -10, 0}, {10, 10, 0}, {-10, 10, 0}};
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 3; ++k) add<float>(trm, quad[i][k]);
        const uint8_t rest[12] = {128, 128, 0, 1, 0, 0, 0, 128, 255, 0, 0, 128};   // normal (0,0,-1), slot 1, u, v
        trm.insert(trm.end(), rest, rest + 12);
    }
    ItemModel m;
    uint16_t tex = 0;
    check(trm_parse(trm.data(), trm.size(), &m, &tex), "parsed");
    check(tex == 5021 && m.idx.size() == 6 && m.pos.size() == 12, "texture id, 2 triangles, 4 vertices");
    check(m.radius > 14.1f && m.radius < 14.2f && m.centre[0] == 0.f, "bounding radius ~14.14 around the origin");
    check(m.uv[0] > 0.49f && m.uv[0] < 0.51f, "u from its byte (128 -> ~0.5)");
    check(!trm_parse(trm.data(), 20, &m, &tex), "a cut-off file is refused");
    trm[3] = 3;
    ItemModel bad;
    check(!trm_parse(trm.data(), trm.size(), &bad, &tex), "another version is refused");

    printf("3. Rendering\n");
    m.tex.assign(1, 0xFFFFFFFFu);
    m.tw = m.th = 1;
    std::vector<uint32_t> img(64 * 64);
    model_render(m, 0.f, 0.f, 0.f, 64, img.data());
    check((img[32 * 64 + 32] >> 24) == 255, "the middle is covered");
    check((img[0] >> 24) == 0, "the corner is not (the quad's corners reach about 0.7 of the way)");
    int edge = 0;
    for (uint32_t p : img) edge += ((p >> 24) > 0 && (p >> 24) < 255);
    check(edge > 0, "the edges are anti-aliased (partly covered pixels)");
    model_render(m, 1.5707963f, 0.f, 0.f, 64, img.data());
    int covered = 0;
    for (uint32_t p : img) covered += (p >> 24) > 0;
    check(covered < 64 * 4, "turned 90 degrees the flat quad is seen edge-on: almost nothing");

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
