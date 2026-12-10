// Remastered item models for the weapon wheel (model.cpp): the game's own .TRM model and its BC7 .DDS texture, read
// from the game folder at run time and drawn by a small software renderer into a premultiplied BGRA picture. Nothing
// of the game's is shipped with the mod.
#pragma once
#include <cstdint>
#include <vector>

namespace trmod {

struct ItemModel {
    std::vector<float> pos;        // x, y, z per vertex (the model's own units; y down, as the game)
    std::vector<float> nrm;        // unit normal per vertex
    std::vector<float> uv;         // u, v per vertex, 0..1
    std::vector<uint16_t> idx;     // triangles
    std::vector<uint32_t> tex;     // RGBA8 (r in the low byte), tw x th
    int tw = 0, th = 0;
    float centre[3] = {0, 0, 0};   // middle of the bounding box
    float radius = 1.f;            // half the bounding box's diagonal
    bool ok() const { return !idx.empty() && !pos.empty(); }
};

// Parse a TR I-III Remastered .TRM (version 2) from memory. The texture is not loaded here. False if it is not one.
bool trm_parse(const uint8_t* data, size_t size, ItemModel* out, uint16_t* texture_id);
// Decode one 4x4 BC7 block into 16 RGBA8 pixels (r in the low byte), row by row.
void bc7_block(const uint8_t block[16], uint32_t out[16]);
// One mip of a DX10 BC7 .DDS file into RGBA8 (r in the low byte), w x h. False if missing or not one.
bool dds_bc7_file(const wchar_t* path, int mip, std::vector<uint32_t>* out, int* w, int* h);
// Load <dir>\ITEM\<name>.TRM and the texture it names from <dir>\TEX (mip `mip` of the DDS). False if missing.
bool model_load(const wchar_t* game_dir, const wchar_t* name, int mip, ItemModel* out);
// Draw the model turned by yaw (about the vertical axis) then pitch (about the horizontal one), both radians, fitted
// into a size x size picture: premultiplied BGRA, transparent around it. Rendered at 2x and filtered down.
void model_render(const ItemModel& m, float yaw, float pitch, float roll, int size, uint32_t* out);

}  // namespace trmod
