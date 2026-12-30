// The two shows follow their own clocks. The other sounds are things she does by the water.
#pragma once
#include <cstdint>
#include <string>

namespace trmod { namespace seavoice {
enum Which : int { Visit, Coin, Knock, Answer, Call, Whale, Whichs };
void shore(bool nearby);                                   // control thread: keep the whale only when she can hear it
void load(const std::wstring& folder);                    // once, on a thread of its own; any thread may ask
void play(Which w, float gain = 1, float pan = 0);        // control thread. pan: -1 left .. 1 right
void turned(float right, float ahead);                    // control thread: where the open sea lies from the lens (sine and cosine)
void render(int16_t* stereo, int frames);                 // audio thread, 44100 Hz: added to what is in the buffer, which steps back a little
} }
