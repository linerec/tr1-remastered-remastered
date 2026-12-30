// The mod's own sounds and the acoustics of places (Mod sound_mod, sound.cpp; docs/SOUNDS.md describes the files).
//
// Content: trr_sounds\*.sound next to the proxy DLL, and the WAV files they name.
#pragma once

#include "engine_voice.h"

namespace trmod {
namespace acting { struct Pose; }
namespace sound {

// Game thread. Lara's room lies under the open sky (false: indoors, a cave, or no level).
bool outdoors();
// The same for the camera, who hears it: held for a moment at a doorway. And whether it is under water.
bool open_air();
float gun_decay(); // BANG
bool drowned();
// Game thread. 0..1: somebody speaks who must be understood (1: a voice; less: a scene with words to read).
float speaking();

// Game thread. Starts the one-shot [sound <id>] of the current level (again: from its beginning). false: there is no
// such sound here, its file is missing, or the mod's sounds are off. `gain`: this one time, on top of its volume.
bool play(const char* id, float gain = 1);

// Game thread. Fades a one-shot out (a tenth of a second).
void stop(const char* id);

// Game thread. Bind a zero serial to the current play. -1 if ended or replaced.
int cursor(const char* id, unsigned& serial);
// Game thread, only the current spoken WAV. Music and room beds never drive the mouth.
int speech_lead(const char* id);
void speech(unsigned serial, int ms, acting::Pose& pose);

// Game thread, every tick while it runs. The motorbike's engine as it is now, at (x, y, z) in blocks.
void engine(const EngineSound& e, float x, float y, float z);

}  // namespace sound
}  // namespace trmod
