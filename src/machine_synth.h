// Every noise of the machines, made here sample by sample: tones as the network made them, tunes of our own, coins,
// keys, bells, reels. Speech alone is recorded (speech.h): it comes as a clip and gets the machine's sound here. Pure: test/machine_synth_test.cpp writes WAV files of everything. The audio thread calls render(),
// the game thread publishes a Scene and drops one-shots; neither waits.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace machsnd {

constexpr int kRate = 22050;                              // inside; render() doubles it
constexpr int kTunes = 12;                                // 9 10 11: Christmas
float tune(int id, double seconds);                       // a sample of one of our tunes at that second; they go round
double tune_length(int id);

// ---------------------------------------------------------------------------------------------------- the scene
enum Shot : uint8_t {
    LIFT,
    HANG,
    KEY,
    COIN,
    COIN_BAD,
    COIN_TRAY,
    COIN_TAKE,
    CARD_IN,
    CARD_READ,
    CARD_BAD,
    CARD_OUT,
    RELAY,
    CLEAR,
    DOOR_OPEN,
    DOOR_SHUT,
    PAPER,
    BEEP,
    PIP,
    RUBBER,
    DECK_DOWN,
    DECK_UP,
    DECK_BLOCKED,
    DECK_SLAM,
    DECK_LID,
    DECK_LID_SHUT,
    DECK_START,
    PENCIL,
    PAGER,
    PAGER_KEY,
    TV_ON,
    TV_OFF,
    KNOCK,
    kShots
};
enum Band : uint8_t {
    EAR,
    ROOM,
    OUTSIDE,
    WALL
};    // through a receiver, beside one, in the street, from behind glass or a wall

struct Outlet {                                           // one loudspeaker somewhere
    uint8_t channel = 0, band = ROOM;
    float left = 0, right = 0;
};
struct Channel {                                          // what a loudspeaker says
    uint8_t kind = 0;    // 0 nothing 1 tune 3 jingle 4 key tones 5 outside 6 carrier hiss 7 crowd 8 whistle of
                         // a closed station 9 a recording (clip): speech, or a tape's music
    int16_t id = 0;
    unsigned serial = 0;                                  // changes with every new piece
    float into = 0, length = 0, speed = 1, level = 1, hiss = 0, wow = 0;
    char text[16] = "";                                   // the keys of 4
    const int16_t* clip = nullptr;                        // it stays where it is as long as the game runs
    uint32_t frames = 0, rate = kRate;
};
constexpr int kChannels = 5, kOutlets = 14;
struct Scene {
    bool active = false;
    float muffle = 0;                                     // the game's own sound behind a shut door, 0..1
    uint8_t tone = 0;                                     // exchange::Tone, in the receiver
    float tone_age = 0, tone_level = 0;
    float line = 0;                                       // the line itself: hum and a little rustle
    float hold = 0;                                       // a key held down
    char key = 0;
    float bell[2] = {};                                   // a box ringing in the street
    float bell_far = 0;                                   // 0 beside it .. 1 round the corner
    float reel = 0, reel_pitch = 0;                       // the recorder's motor
    float whine = 0;                                      // a television's line whistle
    float lamp = 0;                                       // the tube in the box's roof
    Channel channel[kChannels];
    Outlet outlet[kOutlets];
};
void publish(const Scene& s);                             // game thread
void shot(Shot s, float left = 1, float right = 1, float arg = 0);   // game thread
void render(int16_t* stereo, int frames);    // audio thread: 44100 Hz, adds to what is there (and dulls it)
void reset();                                             // silence, at once
struct Meters { float peak = 0, rms = 0; };
Meters meters();
}  }  // namespace trmod::machsnd
