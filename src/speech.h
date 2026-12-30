// Recorded speech outside the film: one file (1\trr_city\voices.trv, made by laras_home/city/voices.py), one loader. Whoever plays a story
// uses the first half; the machines of the town (telephones, radio, television) the second, because they play a recording
// through a band of their own. A recording is found by a number; what has no recording is not heard, and nothing says so but story().
// Nothing here waits: a line is read and unpacked on a thread of its own. Ask one line ahead and it is there when it is wanted.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace trmod { namespace speech {
// ---- which line. A story's: the first eight bytes of sha256 of "who|words", the words as they stand in the .quest file (UTF-8).
uint64_t key(const char* who, const char* words);
// JOY sound. Optional city wall test, simulation thread only.
inline bool (*blocked)(const float*, const float*) = nullptr;
// ---- simulation thread
enum Kind : int { Face, Herself, Telephone };             // face to face; half aloud, dry, a little lower; through a receiver
void ready(uint64_t key);                                 // it may be wanted soon. A dozen or so are kept, the one longest unasked goes first
int length_ms(uint64_t key);                              // of the recording, at once; 0: there is none
// Starts it; the line spoken before fades away in 60 ms. at: level units, null: in her head. 0: no such recording. If it is not
// unpacked yet it begins as soon as it is (a few hundredths of a second), and heard_ms counts from there.
uint32_t say(uint64_t key, const float* at, int kind);
void move(uint32_t line, const float* at);
void stop(uint32_t line, int fade_ms);
int heard_ms(uint32_t line);                              // -1: it is over, or was never one
const uint8_t* shape(uint64_t key, int* steps);           // how loud it is, every 20 ms, 0..255: for a mouth. Null until it is unpacked
float speaking();                                         // 0..1 how far everything else steps back just now (sound::speaking asks)
void quiet();                                             // another level: silent, and forgotten
// The loudspeaker of a room: a horn's narrow sound and the room's echo, which goes on after the last word. It has a lane of its own: an
// announcement neither stops who is speaking nor is stopped by it. at: the horn, level units; full level up to 6500 of them, gone at
// 10400. echo: 1 a station's hall, .3 a room for twenty people, 0 none. Gives the length in milliseconds, 0: there is no recording.
int announce(uint64_t key, const float* at, float echo, bool horns = false);
void hush_hall(int fade_ms);                              // she leaves the room. May be called at any time, also after close()
std::string story();                                      // for the log and the test channel

// ---- the machines
struct Clip { const int16_t* pcm = nullptr; uint32_t frames = 0, rate = 22050; };
enum State : uint8_t { None, Coming, There };             // None: no recording. The samples stay for ten seconds after the last call
State find(float hertz, float size, const std::wstring& words, Clip& out);       // the whole line, put together from its parts (voice_lines.h)
void expect(float hertz, float size, const std::wstring& words);

// ---- once
void open(const wchar_t* file, void (*report)(const char*, ...) = nullptr); // JOY net                           // when the mod starts; no file: everything is None
void close();
void tick(bool paused, float volume);                     // simulation thread, every step: a menu or the map stops a line where it is
void ears(const float* at, float forward_x, float forward_z);                               // simulation thread: who hears it, level units
void render(int16_t* stereo, int frames);                 // audio thread, 44100 Hz: adds what a story says
} }  // namespace trmod::speech
