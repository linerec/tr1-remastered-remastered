// The mod's own sounds and the acoustics of places (Mod sound_mod, sound.cpp; docs/SOUNDS.md describes the files).
//
// Content: trr_sounds\*.sound next to the proxy DLL, and the WAV files they name.
#pragma once

#include "engine_voice.h"

namespace trmod {
namespace sound {

// Game thread. Lara's room lies under the open sky (false: indoors, a cave, or no level).
bool outdoors();

// Game thread. Starts the one-shot [sound <id>] of the current level (again: from its beginning). false: there is no
// such sound here, its file is missing, or the mod's sounds are off.
bool play(const char* id);

// Game thread. Fades a one-shot out (a tenth of a second).
void stop(const char* id);

// Game thread, every tick while it runs. The motorbike's engine as it is now, at (x, y, z) in blocks.
void engine(const EngineSound& e, float x, float y, float z);

}  // namespace sound
}  // namespace trmod
