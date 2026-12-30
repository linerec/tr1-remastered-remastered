// Device-independent content and mixer. The audio thread never changes a Bank.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine_voice.h"
#include "lip_sync.h"
#include "home_score.h"
#include "vehicle_sound_bridge.h"

namespace trmod { namespace sound {
constexpr size_t kMaxSounds = 384;
constexpr size_t kHead = 4096;   // frames of an Ogg clip decoded at load: loop seams and restarts read them, not the stream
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
struct Stream;   // an Ogg decoder (sound_mix.cpp): opened with the clip, on the loader's thread, used by the audio thread alone
// A WAV is decoded whole into pcm. An Ogg Vorbis file (a game's own TRACKS\*.OGG) stays compressed in ogg and is
// decoded while it plays; pcm then holds only its first kHead frames, and frames its whole length.
struct Clip {
    int rate = 44100, channels = 1;
    std::vector<int16_t> pcm;
    std::vector<uint8_t> ogg;
    size_t frames = 0;
    std::vector<lip::Cue> phones;
    std::shared_ptr<Stream> stream;   // of an Ogg clip; goes with the bank, so that nothing is allocated or freed while it sounds
};
inline size_t length(const Clip& c) { return c.ogg.empty() ? c.pcm.size() / c.channels : c.frames; }
struct Entry {
    std::string id, source, follow;
    int line = 0, level = 0;
    bool bed = false, music = false, begin = false, positioned = false, stand_in = false;
    Point at;
    float volume = 1, fade = 2000, inner = 8, outer = 140;
    std::vector<std::string> where, files;
    std::vector<int> file_lines;
    std::vector<Clip> clips;
    score::Cue cue = score::Quiet;
};
struct Bank {
    veh::DriveBank drive;
    unsigned scoreMask = 0;
    std::vector<Space> spaces;
    std::vector<Entry> entries;
    std::vector<std::string> problems;
};
void parse(const std::string& text, const std::string& file, Bank& bank);
// `track = 3:27` names the game's own file ..\..\3\TRACKS\27.OGG, relative to trr_sounds (in the game's 1 folder).
bool track_file(const std::string& value, std::string& path);
bool decode_wav(const std::vector<uint8_t>& bytes, Clip& clip, std::string& error);
bool is_ogg(const std::vector<uint8_t>& bytes);
bool decode_ogg(std::vector<uint8_t> bytes, Clip& clip, std::string& error);
int choose_space(const Bank& bank, int level, int room, Point p, bool outside);
// The `where = outdoors` space of the level (the fallback for unclaimed outdoor rooms), or -1.
int fallback_space(const Bank& bank, int level);
float distance_gain(float distance, float inner, float outer);
float pan(Point listener, Point source, float forward_x, float forward_z);
// Hold a new place for 300 ms; transient doorway rooms never reach the mixer / reverb.
struct Hold {
    int value = -999, candidate = -999;
    uint64_t since = 0;
    int update(int next, uint64_t now);
};
struct Control { uint32_t serial = 0; int variant = -1; bool playing = false; float gain = 1; };
struct State {
    const Bank* bank = nullptr;
    uint64_t tick = 0;
    int level = -1, space = -1;
    int region = -1;   // the space the camera was last in outdoors: its beds stay audible, muffled, indoors
    bool active = false, outside = false, water = false;
    Point eye;
    float forward_x = 0, forward_z = 1, sfx = 1, music = 1, beds = 1;
    bool carRadio = false;
    std::array<Control, kMaxSounds> controls{};
    EngineSound engine;   // the motorbike (bike.cpp), at engine_at
    Point engine_at;
    float rain = 0;
    bool underCover = false;
    score::Cue cue = score::Quiet;
    bool dialogue = false;
    bool own = false;  // Home has a sound of its own now (city_ears.cpp): the beds that stand in for one are silent
    float speech = 0;  // 0..1: somebody speaks; beds step back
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
    // Only the audio thread calls render. bank() acknowledges ownership to the producer. Voices are
    // reset before a new bank is acknowledged; their decoders belong to the old one.
    void render(int16_t* stereo, size_t frames, const State& state, uint64_t now);
    void silence(const Bank* bank) {
        bank_ = bank; master_ = 0; scoreGain_ = 1; voices_ = {};
        veh_audio_.bind(bank ? &bank->drive : nullptr);
        street_audio_.bind(bank ? &bank->drive : nullptr);
        veh_tail_ = street_tail_ = 0;
    }
    unsigned take_music_starts() { return music_starts_.exchange(0, std::memory_order_relaxed); }
    uint64_t take_drive_starts() { return drive_starts_.exchange(0, std::memory_order_relaxed); }
    const Bank* bank() const { return bank_; }
    // Game thread. Milliseconds mixed for this particular play, 0 pending, -1 finished.
    int cursor(size_t index, uint32_t serial) const;
private:
    const Bank* bank_ = nullptr;
    float master_ = 0, scoreGain_ = 1;
    std::array<Voice, kMaxSounds> voices_{};
    std::array<std::atomic<uint64_t>, kMaxSounds> clocks_{};
    // Two independent, band-limited fields of impacts. No assets or
    // allocations on the audio thread, including the first rainy frame.
    struct RainChannel {
        float distant=0, nearBed=0, drip=0, last=0, low=0;
        float sample(unsigned bits, float cutoff);
    };
    RainChannel showers_[2];
    uint32_t noise_=0xeb76c201u;
    float waterGain_=0, waterCut_=1;
    EngineVoice engine_;
    std::atomic<unsigned> music_starts_{0};
    std::atomic<uint64_t> drive_starts_{0};
    veh::VehicleAudio street_audio_;
    int street_tail_ = 0;
    float engine_low_[2] = {}, engine_cut_ = 1;
    veh::VehicleAudio veh_audio_;
    float veh_low_[2] = {}, veh_cut_ = 1;
    int veh_tail_ = 0;
};
} }
