// The part of Kingsmere's sound that turns orders into samples: a bank of clips (laras_home/city/sounds.py makes it),
// voices with two ears, the echoes of a place, wind and a limiter. It knows nothing of the city or the game.
//
// The control thread writes a Scene each step: every voice that ought to be heard, with a key that stays the same as long
// as it is the same voice. The audio thread takes the newest one, starts what is new and fades what is gone. Nothing
// waits, nothing is allocated, and a number that is none (from whatever mistake) is thrown out before it can echo for ever. city_sound.h decides what is in a Scene; tools/citywalk.cpp renders the same to a file.
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace citymix {

constexpr int kRate = 44100, kPlays = 60, kVoices = 76, kTaps = 8, kPiece = 64;
constexpr uint8_t Contact = 8; // JOY sound
enum : uint32_t { Loop = 1, Tone = 2, Lower = 4 };                // loops are played in pieces from anywhere in them; a Tone from turn to turn
enum Bus : uint8_t { Beds, Things, Feet, Road, Buses };

struct Group {
    char name[24];
    uint32_t first, count;
    float level, near_, reach, bend;                    // linear, at near_ metres; metres to silence; how far pitch may wander
    uint32_t flags, pad;
};
struct Clip { uint32_t rate, frames; size_t at; float gain; uint32_t cycles; bool cry = false, street = false; }; // BANG
class Bank {
public:
    bool load(const uint8_t* data, size_t bytes, std::string& why);         // unpacks everything: about 0.2 s
    // Optional, before publishing. Nothing changes if the pack is invalid.
    // CRY: append only after the smaller packs. Group numbers above stay fixed.
    bool cries(const uint8_t* data,size_t bytes,std::string& why) {
        Bank b;
        if(!b.load(data,bytes,why) || b.bytes()>(180u<<20) || clips_.size()+b.count()>65535) return false;
        for(auto& g:b.groups_) if((g.flags & ~Loop) || !(g.level>0 && g.level<=4)) return false;
        for(auto& c:b.clips_) if(!(c.gain>0 && c.gain<=4)) return false;
        clips_.reserve(clips_.size()+b.count());
        groups_.reserve(groups_.size()+b.groups_.size());
        for(auto& c:b.clips_) c.at+=pcm_.size()+steps_.size();
        for(auto& g:b.groups_) g.first+=uint32_t(clips_.size());
        steps_.insert(steps_.end(),b.pcm_.begin(),b.pcm_.end());
        groups_.insert(groups_.end(),b.groups_.begin(),b.groups_.end());
        clips_.insert(clips_.end(),b.clips_.begin(),b.clips_.end());
        return true;
    }
    bool street(std::vector<uint8_t>& data);
    const uint8_t* ima(const Clip& c) const { return street_.data()+c.at; }
    const char* street_name(int i) const { return reinterpret_cast<const char*>(ima(clip(i))-80); }
    size_t first_street() const { return streetBegin_; }
    bool fight(const uint8_t* d,size_t n,std::string& why) { return append(d,n,why,false); } // JOY sound
    bool joy(const uint8_t* d,size_t n,std::string& why) { return append(d,n,why,true); } // JOY sound
    bool tale(const uint8_t* d,size_t n,std::string& why);     // the sounds of one story, a file of their own (fit_tale_snd.py). VENICE
    bool footsteps(const uint8_t* data, size_t bytes, std::string& why, bool rewind = false);
    int shot(const char* name) const; // BANG
    int find(const char* name) const;                                       // a group, or -1; NAME_r, out of real people's mouths, goes before NAME
    void real_people(bool on) { real_ = on; }                               // before anybody has asked; false: the reckoned voices
    const std::vector<Group>& groups() const { return groups_; }
    size_t count() const { return clips_.size(); }
    const Clip& clip(int i) const { return clips_[size_t(i)]; }
    const int16_t* pcm(const Clip& c) const { return c.street ? nullptr : c.at < pcm_.size() ? pcm_.data() + c.at : steps_.data() + (c.at - pcm_.size()); }  // two samples of room before, three after
    size_t bytes() const { return (pcm_.size() + steps_.size()) * 2; }
private:
    bool append(const uint8_t*,size_t,std::string&,bool movement); // JOY sound
    std::vector<uint8_t> street_;
    size_t streetBegin_=size_t(-1);
    std::vector<Group> groups_;
    std::vector<Clip> clips_;
    std::vector<int16_t> pcm_, steps_;
    size_t gunStart_ = 0, gunEnd_ = 0; // BANG
    bool real_ = true;
};

// A clip number is local to its bank. Carry its bank bit through to the last fade.
struct Selection {
    const Bank* bank;
    int id;
    uint8_t flag;
    const Group& group() const { return bank->groups()[size_t(id)]; }
    explicit operator bool() const { return id>=0; }
};
struct Play {
    uint32_t key = 0;                                   // whose voice; never 0
    uint16_t clip = 0;
    uint8_t flags = 0, bus = Things;                    // Loop, Tone
    float gain = 0;                                     // where the ear is
    float side = 0, ahead = 1;                          // the direction, the ear's axes: sine to the right, cosine ahead
    float cut = 20000;                                  // Hz: air, walls
    float pitch = 1;
    float send = 0;                                     // its share in the echoes of the place
    float wait = 0;                                     // seconds until it starts: sound takes its time
    uint16_t skip = 0;                                   // JOY sound: shared takes can have a lead-in
};
struct Tap { float delay = 0, gain = 0, side = 0; };    // seconds; -1 left .. 1 right
struct Room {
    Tap tap[kTaps];
    float cut = 3000, tail = 1.f, wet = 0, bright = 2500;       // of the echoes; seconds to -60 dB; the tail's loudness and top
};
struct Wind { float low = 0, body = 0, howl = 0, pitch = 420, side = 0; };      // three loudnesses 0..1, the howl's Hz, whence
struct Scene {
    uint32_t stamp = 0;
    float master = 0;
    int count = 0;
    Play play[kPlays];
    Room room;
    Wind wind;
    bool submerged = false;
    bool armed = false; // BANG
    const Bank* deep = nullptr;
    // JOY sound. Control thread only, for positioned orders added after the town.
    void (*cover)(Play&, const float*) = nullptr;
    void under_voice(float amount) {
        if (amount <= 0) return;
        const float k = 1 - .65f * amount;
        for (int i=0; i<count; ++i) {
            Play& p = play[i];
            if (p.bus == Feet || (p.flags & Contact && !(p.flags & Loop))) continue;
            // Street talk has already fallen 7 dB in hum::duck.
            const unsigned kind = p.key >> 24;
            p.gain *= kind == 0xcb || kind == 0xcc ? 1 - .25f * amount : k;
        }
        wind.low *= k; wind.body *= k; wind.howl *= k;
    }
    Selection find(const Bank& city, const char* name) const {
        const int id = deep ? deep->find(name) : -1;
        if (id >= 0) return {deep,id,Lower};
        return {&city,city.find(name),0};
    }
};
struct Meter { float rms[Buses + 3], peak, reduced, ms; int voices; };     // beds things feet road, echoes, wind, all: dBFS

class Mixer {
public:
    bool below() const;                                  // audio thread, including voices still fading
    Mixer();                                            // where its memory comes from: not on the audio thread
    // Adds to a stereo buffer. live: the scene is a fresh one and the game is running; otherwise all fades away.
    void render(int16_t* stereo, size_t frames, const Bank& bank, const Scene& s, bool live);
    Meter meter();                                      // since the last call; any one thread
    bool silent() const { return master_ <= 0; }        // nothing left to fade: the audio thread may skip it
private:
    struct Head { double pos = 0; int left = 0, long_ = 1; };
    struct Ear { float delay = 0, b0 = 1, b1 = 0, x1 = 0, y1 = 0; };
    struct Voice {
        uint32_t key = 0;
        Play now;
        const Bank* source = nullptr;
        bool on = false, fresh = false, dying = false;
        int wait = 0;
        float gain = 0, send = 0, env = 0, k = 1, lp1 = 0, lp2 = 0;
        double step = 1;
        int predictor=0,index=0,next=0;
        float last[4]={};
        Head head[2];
        Ear ear[2];
        float ring[64] = {};
    };
    void take(const Bank& bank, const Scene& s);
    void wipe();                                        // everything that remembers is silent again
    void start(const Bank& bank, Voice& v, const Play& p);
    void voice(const Bank& bank, Voice& v, float* l, float* r, float* send);
    float noise();

    std::array<Voice, kVoices> voices_{};
    uint32_t stamp_ = 0, seed_ = 0x6d2b79f5u;
    float focus_ = 0, street_ = 1, cry_ = 1; // BANG
    float master_ = 0, goal_ = 0, lim_ = 1, held_[2][kPiece] = {}, held_peak_ = 0;
    int spent_ = kPiece;                                // samples of held_ already given out
    float give_[2][kPiece] = {};
    // the place
    struct Echo { float from = 0, to = 0, mix = 1, gain = 0, side = 0, low = 0; };
    Echo echo_[kTaps];
    static constexpr int kLine = 1 << 16;
    std::vector<float> line_ = std::vector<float>(size_t(kLine), 0.f);
    unsigned at_ = 0;
    static constexpr int kDelays = 8;
    std::vector<float> comb_[kDelays];
    unsigned comb_at_[kDelays] = {};
    float decay_ = -1, water_ = 0, muffled_[2] = {};
    float comb_low_[kDelays] = {}, comb_gain_[kDelays] = {}, wet_ = 0, echo_cut_ = .3f, tail_cut_ = .3f, send_low_ = 0;
    // the wind
    struct Svf { float a = 0, b = 0; float band(float x, float g, float k); };
    Svf low_[2], body_[2], howl_[2];
    Wind wind_;
    // what the meter sees
    std::atomic<double> sum_[Buses + 3] = {};
    std::atomic<uint64_t> seen_{0};
    std::atomic<float> top_{0}, less_{1}, ms_{0};
    std::atomic<int> loud_{0};
};
} }
