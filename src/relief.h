// Relief maps for the parallax of masonry and carvings (rock.cpp): the height of a texture's surface guessed from its
// colours, as tools like CrazyBump do. Nothing is shipped: the maps are made from the game's own .DDS at level load.
#pragma once
#include <cstdint>
#include <vector>

namespace trmod {

constexpr int kReliefSize = 256;   // the maps are kReliefSize x kReliefSize (the textures are 512: half their texels)

// The height of a tiling texture's surface (out: kReliefSize^2 bytes, 255 the top of a stone .. 0 the bottom of the
// deepest groove) from its colours (RGBA8, r in the low byte, n x n, n a multiple of kReliefSize). Returns the share of
// the texture that became grooves (0 .. 1): a texture with none, or with dark everywhere, has no use for the parallax.
float relief_height(const uint32_t* rgba, int n, uint8_t* out);

// The same from <game_dir>\TEX\<id>.DDS (BC7). False if it cannot be read.
bool relief_load(const wchar_t* game_dir, int id, std::vector<uint8_t>* out, float* grooves);

// Optional trr_materials\<id>.DDS, BC7 512 square. Red is height, green is gloss.
bool relief_material(const wchar_t* game_dir, int id, std::vector<uint8_t>* rg);

}  // namespace trmod
