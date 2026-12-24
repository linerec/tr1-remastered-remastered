// Offline test for wide_tex.h: the vertex encoding of layers over 255 (and what the patched shaders read back), the
// slices of the texture array, the shader patch on the game's own room shaders, and the moved list's lea.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/wide_tex.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

// The patched shader's decode, in float as the GPU does it (aCoord is a signed short, not normalized).
static int shader_layer(uint8_t n3, int16_t p3, float* w) {
    float cw = static_cast<float>(p3), hi = 0.0f;
    if (cw < 0.0f) {
        const float q = -cw - 1.0f;
        hi = std::floor(q / 4096.0f);
        cw = (q - hi * 4096.0f) * 8.0f;
    }
    *w = cw;
    return static_cast<int>(static_cast<float>(n3) + 256.0f * hi + 0.5f);
}

// tomb123.exe's room vertex shaders 0xACC10 (sway) and 0xB4CD0 (animated layers), main() as in the exe
static const char k_sway[] =
    "#version 150\nin vec4 aCoord;\nin vec4 aNormal;\nin vec4 aLight;\nin vec4 aColor;\nout float vLayer;\n"
    "void main() {\n"
    "    vec4 coord = vec4(aCoord);\n"
    "    vec4 normal = vec4(aNormal);\n"
    "    vLayer = normal.w;\n"
    "    float weight = coord.w / 32767.0;\n"
    "}\n";
static const char k_anim[] =
    "#version 150\nin vec4 aCoord;\nin vec4 aNormal;\nout float vLayer;\n"
    "void main() {\n"
    "    vec4 coord = vec4(aCoord);\n"
    "    vec4 normal = vec4(aNormal);\n"
    "    int frame = 0;\n"
    "    vLayer = normal.w + frame;\n"
    "}\n";
static const char k_model[] =   // a model shader: vec3 aCoord, its layer from aExtra
    "#version 150\nin vec3 aCoord;\nin vec4 aExtra;\nout float vLayer;\n"
    "void main() {\n"
    "    vLayer = floor(aExtra.x * 255.0 + 0.5);\n"
    "}\n";

int main() {
    // encoding
    bool round = true, same_low = true, sign = true, gpu = true, weight_ok = true;
    for (int layer = 0; layer <= wide::MAX_LAYER; ++layer) {
        for (int weight : {0, 1, 7, 8, 1000, 16384, 32760, 32767}) {
            uint8_t n3 = 0;
            int16_t p3 = 0;
            if (!wide::encode(layer, weight, n3, p3)) { round = false; continue; }
            int w = -1;
            round = round && wide::decode(n3, p3, &w) == layer;
            if (layer <= 255) same_low = same_low && n3 == layer && p3 == weight && w == weight;
            else weight_ok = weight_ok && std::abs(w - weight) <= 7;
            sign = sign && ((p3 < 0) == (layer > 255));
            float gw = 0.0f;
            gpu = gpu && shader_layer(n3, p3, &gw) == layer && static_cast<int>(gw) == w;
        }
    }
    check(round, "every layer 0..2047 with any weight comes back from encode/decode");
    check(same_low, "layers up to 255 are stored as before (n[3] = layer, p[3] = weight)");
    check(sign, "p[3] is negative exactly for layers over 255 (no TR1-3 .TRG has a negative p[3])");
    check(weight_ok, "over 255 the weight keeps 1/8 of its steps (within 7 of 0..32767)");
    check(gpu, "the shader's float decode gives the same layer and weight");
    uint8_t n3;
    int16_t p3;
    check(!wide::encode(2048, 0, n3, p3) && !wide::encode(-1, 0, n3, p3) && !wide::encode(10, 32768, n3, p3),
          "layer 2048, a negative layer and weight 32768 are refused");
    check(wide::encode(2047, 32767, n3, p3) && p3 == -32768, "layer 2047 at full weight: p[3] = -32768, the end of int16");

    // slices
    check(wide::slices_for(163, 384, 2048, false) == 384, "a vanilla level (163 pictures): 384 slices as before");
    check(wide::slices_for(383, 384, 2048, false) == 384, "383 pictures: still 384");
    check(wide::slices_for(384, 384, 2048, false) == 512, "384 pictures: 512 slices (385 + 64, in steps of 128)");
    check(wide::slices_for(600, 384, 2048, false) == 768, "600 pictures: 768");
    check(wide::slices_for(100, 768, 2048, false) == 384, "the next level with 100: back to 384");
    check(wide::slices_for(2047, 384, 2048, false) == 2048, "2047 pictures: 2048 (the usual GL limit)");
    check(wide::slices_for(2047, 384, 1024, false) == 1024, "a GPU with 1024: 1024 (the rest are not loaded)");
    check(wide::slices_for(400, 768, 2048, true) == 768 && wide::slices_for(100, 768, 2048, true) == 768,
          "in a level it never shrinks");
    check(wide::slices_for(800, 768, 2048, true) == 896, "in a level it grows when it must");
    check(wide::slices_for(94, 32, 2048, false, true) == 128 && wide::slices_for(64, 32, 2048, false, true) == 128 && wide::slices_for(20, 384, 2048, false, true) == 64,
          "a stage laid beside: 94 pictures 128 slices, 20 pictures 64");
    check(wide::slices_for(120, 128, 2048, true, true) == 128 && wide::slices_for(130, 128, 2048, true, true) == 192, "it grows by itself when more are loaded for it");
    check(wide::slices_for(100, 128, 2048, true) == 128, "and is left as it is when it becomes the live one");
    check(wide::slices_for(140, 128, 2048, true) == 384, "until an outfit asks for more: then it is one like any other");
    check(wide::slices_for(100, 128, 2048, false) == 384, "a level start has 384 again");

    // the shader patch
    std::string s = k_sway;
    const bool p1 = wide::patch_vs(s);
    check(p1 && s.find("vLayer = normal.w + 256.0 * wl_hi;") != std::string::npos &&
              s.find("vec4 coord = vec4(aCoord);\n    float wl_hi = 0.0;") != std::string::npos &&
              s.find("coord.w = (wl_q - wl_hi * 4096.0) * 8.0;") < s.find("float weight = coord.w / 32767.0;"),
          "the sway shader: decoded before its weight is read, the layer gets the high bits");
    check(!wide::patch_vs(s), "a patched shader is not patched again");
    s = k_sway;
    s.insert(s.find("    vLayer"), "    normal.xyz = normalize(normal.xyz - 127.0);\n");
    s.insert(s.find("    float weight"), "    float t = uModelMatrix[3].x * uParams.y;\n");
    check(wide::patch_vs(s) && s.find("coord.yz = centre + spin") < s.find("vLayer = normal.w") &&
          s.find("normal.xz = spin") != std::string::npos &&
          s.find("vLayer = normal.w + 256.0 * wl_hi;") != std::string::npos && !wide::patch_vs(s),
          "rigid wheel and dish rotate before projection and preserve wide layers");
    s = k_anim;
    check(wide::patch_vs(s) && s.find("vLayer = normal.w + 256.0 * wl_hi + frame;") != std::string::npos,
          "the animated shader keeps its frame");
    s = k_model;
    check(!wide::patch_vs(s) && s == k_model, "a model shader is left alone");

    // the moved list's lea
    uint8_t* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const uintptr_t list = reinterpret_cast<uintptr_t>(code) + 0x8000, moved = reinterpret_cast<uintptr_t>(code) + 0x100;
    const uint8_t lea_r13[3] = {0x4C, 0x8D, 0x2D};   // lea r13, [rip + d] (as at 0x971DC)
    memcpy(code + 0x40, lea_r13, 3);
    const int32_t d = static_cast<int32_t>(list - (reinterpret_cast<uintptr_t>(code) + 0x40 + 7));
    memcpy(code + 0x43, &d, 4);
    check(wide::lea_target(code + 0x40) == list, "lea r13, [rip -> list] read");
    check(!wide::retarget_lea(code + 0x40, list + 2, moved), "a lea to somewhere else is not moved");
    check(wide::retarget_lea(code + 0x40, list, moved) && wide::lea_target(code + 0x40) == moved &&
              memcmp(code + 0x40, lea_r13, 3) == 0,
          "moved: the same register, the new address");
    code[0x80] = 0x48; code[0x81] = 0x8B; code[0x82] = 0x05;   // mov rax, [rip + d]: not a lea
    check(wide::lea_target(code + 0x80) == 0, "a mov is not taken for a lea");
    VirtualFree(code, 0, MEM_RELEASE);

    printf(g_fail ? "wide_tex_test: %d FAILED\n" : "wide_tex_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
