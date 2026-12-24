// More HD pictures in one level: up to 2047 texture layers instead of 255 (wide_tex.cpp).
//
// A level's HD pictures are the texture array of class 3 in tomb123.exe: 512 x 512, BC7, 6 mips, 384 slices (the
// class table at 0xF0440, stride 0x1C: width, height, slices, mips, format, kind, flag). Slice i + 1 holds the picture
// of entry i of the level's id list (1\TEX\<id>.DDS), so a vertex's layer is its list index + 1. Three limits:
//   * the list: tomb1_orig.dll keeps it in a uint16[384] at 0x314340, with another array right after it (0x314640),
//     and the .TRG loader (0x93DD0) copies the file's count into it unchecked; HD models (.TRM, 0x94340) add theirs
//     only while the count is under 0x180;
//   * the loader: the exe's interface +0x240 (0xB2D0: path, ids, count) loads at most 383 of them (+0x248, 0xB320:
//     path, ids, first, count, has no cap) into the 384 slices made once at start-up (0x105A0, glCompressedTexImage3D);
//   * the vertex: a .TRG vertex (20 bytes) holds its layer in one byte (n[3]), so 255 at most.
//
// The engine change:
//   * the list moves to an array of 65536 near the DLL (the four `lea reg, [rip -> list]` at k_list_leas point at it),
//     and the .TRM cap goes from 0x180 to MAX_IDS;
//   * +0x240 / +0x248 are ours: class 3 is made again with as many slices as the list needs (slices_for: 384 while it
//     fits, so a level that fits runs as before) and every entry is loaded;
//   * a vertex with a layer over 255 keeps the low 8 bits in n[3] and puts the rest into p[3] as a negative number:
//     p[3] = -1 - (layer >> 8 << 12 | weight / 8). p[3] is the vertex's weight elsewhere (0..32767: how far it sways,
//     waves, ripples); none of the 64 .TRG files of TR1-3 has a negative one (50,331,648 vertices checked), and the
//     room vertex shaders read aCoord as signed shorts (GL_SHORT, not normalized, tomb123.exe 0x10184). So the game's
//     room vertex shaders (the nine that read `vec4 coord = vec4(aCoord);` and set vLayer from normal.w) are linked
//     again once with a decode (patch_vs): a negative coord.w gives the layer's high bits and the weight back, at 1/8
//     of its precision (4095 steps instead of 32767).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace trmod {
namespace wide {

// tomb1_orig.dll
constexpr uint32_t RVA_LIST = 0x314340;     // uint16[384]: the level's HD texture ids
constexpr int GAME_LIST = 384;
constexpr uint32_t k_list_leas[4] = {0x761DC, 0x94281, 0x947D9, 0x971DC};   // lea reg, [rip + disp32] -> RVA_LIST
constexpr uint32_t RVA_TRM_CAP = 0x94840;   // the TRM loader's `mov eax, 0x180` (B8 80 01 00 00)
constexpr int LIST_CAP = 65536;             // the moved list: any uint16 count fits

// tomb123.exe (Steam build 25209630, as trg_size.h)
constexpr uint32_t X_IFACE = 0x38F400;      // the interface table the DLL calls through
constexpr uint32_t IFACE_LOAD_LIST = 0x240; // void (const char* path, uint16* ids, uint16 count): <= 383 of them
constexpr uint32_t IFACE_LOAD_MORE = 0x248; // void (const char* path, uint16* ids, uint16 first, uint16 count)
constexpr uint32_t X_LOAD_LIST = 0xB2D0;
constexpr uint32_t X_LOAD_MORE = 0xB320;
constexpr uint32_t X_CREATE_CLASS = 0x105A0;  // void (int class): glGenTextures into X_TEX_NAMES[class], the storage
constexpr uint32_t X_CLASSES = 0xF0440;       // int32[7] per class (stride 0x1C); [2] = slices
constexpr uint32_t X_TEX_NAMES = 0xC94E950;   // GLuint[8]: each class's texture
constexpr uint32_t X_BOUND = 0xC6A3578;       // int32[4]: the class the game last bound on texture units 0-3
constexpr uint32_t X_GL_USEPROGRAM = 0xC6AB7E8;   // the exe's GL table: glUseProgram
constexpr int CLASS = 3;
constexpr int GAME_SLICES = 384;

constexpr int MAX_LAYER = 2047;             // 8 bits in n[3], 3 in p[3]
constexpr int MAX_IDS = MAX_LAYER;          // layer = list index + 1

// A vertex's layer and weight (0..32767) as its n[3] and p[3]. Layers up to 255 are stored as before.
inline bool encode(int layer, int weight, uint8_t& n3, int16_t& p3) {
    if (layer < 0 || layer > MAX_LAYER || weight < 0 || weight > 32767) return false;
    n3 = static_cast<uint8_t>(layer & 0xFF);
    if (layer <= 0xFF) {
        p3 = static_cast<int16_t>(weight);
        return true;
    }
    int w = (weight + 4) / 8;
    if (w > 4095) w = 4095;
    p3 = static_cast<int16_t>(-1 - ((layer >> 8) << 12 | w));
    return true;
}

// What the patched shaders read back (weight may be null).
inline int decode(uint8_t n3, int16_t p3, int* weight) {
    if (p3 >= 0) {
        if (weight) *weight = p3;
        return n3;
    }
    const int q = -1 - p3;
    if (weight) *weight = (q & 4095) * 8;
    return n3 + 256 * (q >> 12);
}

// The slices class 3 should have for a list of n ids (slice 0 stays unused, as in the game). At a level start
// (grow_only false) 384 while it fits, else room for n and 64 more in steps of 128 (fewer remakes when an outfit or a
// held model adds some); in the middle of a level only ever more. Never over the GL limit.
// `beside`: for a stage laid beside the live one. There are four at Home with 64 to 94 pictures each, and 384 slices are 134 MB: they get
// room for 32 more, in steps of 32.
inline int slices_for(int n, int have, int gl_max, bool grow_only, bool beside = false) {
    const int need = n + 1;
    int want;
    if (grow_only && need <= have) want = have;
    else if (beside) want = (need + 32 + 31) / 32 * 32;
    else if (!grow_only && need <= GAME_SLICES) want = GAME_SLICES;
    else want = (need + 64 + 127) / 128 * 128;
    if (want > gl_max) want = gl_max;
    if (want < GAME_SLICES && !beside && !(grow_only && want == have)) want = GAME_SLICES;
    return want;
}
extern bool g_beside;          // the level that loads now is such a stage (stage_images.cpp)

// The room vertex shader with the wide layer decode, or false if it is not one (or already has it).
inline bool patch_vs(std::string& s) {
    static const char k_coord[] = "vec4 coord = vec4(aCoord);";
    static const char k_layer[] = "vLayer = normal.w";
    if (s.find("wl_hi") != std::string::npos || s.find("in vec4 aCoord;") == std::string::npos) return false;
    const size_t main = s.find("void main");
    if (main == std::string::npos) return false;
    const size_t at = s.find(k_coord, main);
    if (at == std::string::npos) return false;
    const size_t l = s.find(k_layer, at);
    if (l == std::string::npos || s.find(k_layer, l + 1) != std::string::npos) return false;
    // headlands.py uses the room sway pass as a clock for rigid machinery.
    // The two reserved speed tags are uniform per draw. Rotate in room units
    // before projection so fog, tessellation and the visible surface agree.
    // Keep the original sway expression (its vertex weights are all zero).
    static const char normal[] = "normal.xyz = normalize(normal.xyz - 127.0);";
    const size_t pivot = s.find(normal, at);
    if (pivot != std::string::npos && pivot < l &&
        s.find("float t = uModelMatrix[3].x * uParams.y;", l) != std::string::npos) {
        s.insert(pivot + sizeof normal - 1, R"GLSL(
    if (uParams.y == -723.0 && uParams.w == 965.0) {
        // Lens channels are stored in the red byte of the diffuse light.
        int channel = int(light.r * 255.0 + .5);
        bool lit = (int(uParams.z) & channel) != 0;
        light.rgb = vec3(0.0);
        color.rgb = lit ? color.rgb * 1.28 : vec3(.175, .180, .178);
    }
    if (uParams.y == -721.0 || uParams.y == -722.0) {
        bool wheel = uParams.y == -721.0;
        float phase = uModelMatrix[3].x * (6.28318530718 / (wheel ? 16.0 : 24.0));
        float co = cos(phase), si = sin(phase);
        mat2 spin = mat2(co, si, -si, co);
        vec2 centre = uParams.zw;
        if (wheel) {
            coord.yz = centre + spin * (coord.yz - centre);
            normal.yz = spin * normal.yz;
        } else {
            coord.xz = centre + spin * (coord.xz - centre);
            normal.xz = spin * normal.xz;
        }
    })GLSL");
    }
    s.replace(s.find(k_layer, at), sizeof k_layer - 1, "vLayer = normal.w + 256.0 * wl_hi");
    s.insert(at + sizeof k_coord - 1,
             "\n    float wl_hi = 0.0;   // TRR: a layer over 255 (wide_tex.h)\n"
             "    if (coord.w < 0.0) { float wl_q = -coord.w - 1.0; wl_hi = floor(wl_q / 4096.0);"
             " coord.w = (wl_q - wl_hi * 4096.0) * 8.0; }");
    return true;
}

// Where a `lea reg, [rip + disp32]` at `at` points (7 bytes: REX.W, 8D, modrm with mod 00 rm 101), or 0.
inline uintptr_t lea_target(const uint8_t* at) {
    if ((at[0] & 0xF8) != 0x48 || at[1] != 0x8D || (at[2] & 0xC7) != 0x05) return 0;
    int32_t d;
    memcpy(&d, at + 3, 4);
    return reinterpret_cast<uintptr_t>(at) + 7 + static_cast<intptr_t>(d);
}

// The lea at `at` (pointing to `to`) made to point to `to2`. False if it is no such lea, or `to2` is out of reach.
inline bool retarget_lea(uint8_t* at, uintptr_t to, uintptr_t to2) {
    if (lea_target(at) != to) return false;
    const uintptr_t next = reinterpret_cast<uintptr_t>(at) + 7;
    const int64_t d2 = static_cast<int64_t>(to2) - static_cast<int64_t>(next);
    if (d2 > INT32_MAX || d2 < INT32_MIN) return false;
    const int32_t n = static_cast<int32_t>(d2);
    memcpy(at + 3, &n, 4);
    return true;
}

// wide_tex.cpp
bool setup();          // proxy init: the list, the .TRM cap and the loaders (false: the game's limits stay)
void hook_shaders();   // proxy init, after the mods (rock first): the room shaders are linked again at the first draw
uint16_t* list();      // the level's HD texture id list, wherever it is now
void delete_textures(int n, const uint32_t* names);   // glDeleteTextures, once GL is there

}  // namespace wide
}  // namespace trmod
