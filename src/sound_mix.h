// Device-independent content and mixer. The audio thread never changes a Bank.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine_voice.h"

namespace trmod { namespace sound {
constexpr size_t kMaxSounds = 64;
struct Point { float x = 0, y = 0, z = 0; };
struct Sector { int floor = -127, above = 255; };
struct Room { unsigned flags = 0; std::vector<Sector> sectors; };
std::vector<uint8_t> classify(const std::vector<Room>& rooms);
struct Space {
    std::string id;
    int level = 0, type = 3, amount = 0;
    std::vector<int> rooms;
    bool outside = false, area = false, height = false;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0, y0 = 0, y1 = 0;
};
struct Clip { int rate = 44100, channels = 1; std::vector<int16_t> pcm; };
struct Entry {
    std::string id, source;
    int line = 0, level = 0;
    bool bed = false, music = false, begin = false, positioned = false;
    Point at;
    float volume = 1, fade = 2000, inner = 8, outer = 140;
    std::vector<std::string> where, files;
    std::vector<int> file_lines;
    std::vector<Clip> clips;
};
struct Bank {
    std::vector<Space> spaces;
    std::vector<Entry> entries;
    std::vector<std::string> problems;
};
void parse(const std::string& text, const std::string& file, Bank& bank);
bool decode_wav(const std::vector<uint8_t>& bytes, Clip& clip, std::string& error);
int choose_space(const Bank& bank, int level, int room, Point p, bool outside);
float distance_gain(float distance, float inner, float outer);
float pan(Point listener, Point source, float forward_x, float forward_z);
// Hold a new place for 300 ms; transient doorway rooms never reach the mixer / reverb.
struct Hold {
    int value = -999, candidate = -999;
    uint64_t since = 0;
    int update(int next, uint64_t now);
};
struct Control { uint32_t serial = 0; int variant = -1; bool playing = false; };
struct State {
    const Bank* bank = nullptr;
    uint64_t tick = 0;
    int level = -1, space = -1;
    bool active = false, outside = false, water = false;
    Point eye;
    float forward_x = 0, forward_z = 1, sfx = 1, music = 1, beds = 1;
    std::array<Control, kMaxSounds> controls{};
    EngineSound engine;   // the motorbike (bike.cpp), at engine_at
    Point engine_at;
};
struct Voice {
    double pos = 0;
    float envelope = 0, gain = 0, left = 1, right = 1, filter = 1, low[2] = {};
    uint32_t serial = 0;
    int variant = -1;
    bool playing = false;
};
class Mixer {
public:
    // Only the audio thread calls render. bank() acknowledges ownership to the producer.
    void render(int16_t* stereo, size_t frames, const State& state, uint64_t now);
    void silence(const Bank* bank) { bank_ = bank; master_ = 0; voices_ = {}; }
    const Bank* bank() const { return bank_; }
private:
    const Bank* bank_ = nullptr;
    float master_ = 0;
    std::array<Voice, kMaxSounds> voices_{};
    EngineVoice engine_;
    float engine_low_[2] = {}, engine_cut_ = 1;
};
} }
