// What Lara can do in the rooms of Kingsmere: one thing at a time, begun with the action key at a place of rooms.trr
// (RoomKit.use in laras_home/city/room_kit.py names it). Metres of the room. city_rooms.cpp asks and shows.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "city_rooms_gl.h"
#include "machine_gl.h"

#define ROOMS_PLAY_MUSIC 1                          // Play::music is there

namespace trmod { namespace city { namespace play {
struct Sound { const char* name; float p[3]; float gain; };
struct Mark { float p[3] = {}, yaw = 0; bool there = false; };     // a spot the furniture has left for us
class Play;
class Thing {                                       // one thing to do
public:
    virtual ~Thing() = default;
    virtual void begin(Play&) {}
    // Control thread, every step while she is at it. pressed: action, once; keys: the game's input bits, fresh ones apart.
    virtual bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) = 0;       // false: done
    virtual void idle(Play&, float) {}              // every step while she is in the room and not at it
    virtual void show(Play&, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>&) {}
    virtual bool view(float* from, float* look) { (void)from; (void)look; return false; }
    virtual bool seated() const { return false; }   // walking keys end it
    virtual bool page(std::vector<uint32_t>&, int&, int&, uint64_t&) { return false; }           // a sheet held up before her
    virtual bool whole() const { return false; }    // that sheet covers the whole picture
    // The camera of view() stands exactly as it says: nothing is made room for at the foot of the picture (rooms_camera).
    virtual bool exact() const { return false; }
    // view() is what she sees, and nobody sees herself: she is not drawn meanwhile (city_rooms_unseen.h). True: somebody else looks at her.
    virtual bool onlooker() const { return false; }
};
class Play {
public:
    int at = -1;
    std::string name;
    void* ctx = nullptr;
    void (*outside)(void*, float, float, float, float*) = nullptr;
    std::vector<uint32_t> arrived;                  // citizens who went in at some door lately
    std::vector<std::pair<std::string, std::wstring>> said;          // keys of rooms_words.txt, and what goes into {t}
    std::vector<Sound> sounds;
    float lara[3] = {}, yaw = 0;
    float hour = 12, rain = 0;
    int day = 0;                                    // of 1997, 0 the first
    uint32_t dice = 1;
    bool keeper = true;                             // who serves her is the one the place is known for, not a helper
    // Something that plays on for as long as a Thing says so, every step: a clip of the bank from its beginning, again and
    // again. hush: how far everything else goes quiet, 0..1 (headphones).
    std::string music;
    float music_gain = 1, music_p[3] = {}, hush = 0;
    float lens = 1;                                 // the picture drawn closer, while view() has her eyes; every step anew
    float train = 0;                                // one goes over this very house: 0 .. 1
    // What the keys do just now, for the strip at the foot of the picture: L"E", L"\u2190 \u2192" (L"{use}" does as well) and a key
    // of rooms_words*.txt. Every step anew, in step(). The strip draws the key or the pad's button; never paint one on a sheet.
    std::vector<std::pair<std::wstring, std::string>> hints;

    void enter(int room, const std::string& name_);
    void stop();
    bool busy() const { return now_ != nullptr; }
    bool seated() const;
    bool start(const std::string& what, const float* p);
    void step(bool pressed, uint32_t keys, uint32_t fresh, float dt);
    bool view(float* from, float* look) const;
    void show(std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s);
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of);
    bool whole() const { return now_ && now_->whole(); }
    bool exact() const { return now_ && now_->exact(); }
    bool onlooker() const { return now_ && now_->onlooker(); }

    void say(const std::string& key, const std::wstring& t = L"") { said.push_back({key, t}); }
    void sound(const char* n, const float* p, float gain = 1) { sounds.push_back({n, {p[0], p[1], p[2]}, gain}); }
    Mark mark(const std::string& n) const;
    float unit() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
private:
    std::map<std::string, std::unique_ptr<Thing>> thing_;           // by use, as long as she stays in the room
    Thing* now_ = nullptr;
};
void open(const std::map<std::string, int>& pictures, const rooms::File& file);       // render thread
void close();
void paint(double seconds);                         // render thread: uploads what canvas() was given
int picture(const std::string& name);               // of RAWP, or one made with canvas(); -1 none yet
// A picture the processor draws: asked for in show(). Uploaded before the next frame when the stamp is another one.
int canvas(const std::string& name, int w, int h, const std::vector<uint32_t>& rgba, uint64_t stamp);
int model(const std::string& name);                 // of rooms.trr, for Extras; -1 none
std::unique_ptr<Thing> make(const std::string& what, const float* p);        // null: nothing to do there
// Things of single places register themselves here (city_rooms_*.cpp).
using Maker = std::unique_ptr<Thing> (*)(const std::string& what, const float* p);
struct Registered { Registered(const char* prefix, Maker m); };
// What a room shows by itself, also to the street: loaves on a shelf by the hour, a train in the window. Every step for every
// room she is near, whether she is in it or not. seconds: runs on. At most 60 Extras; Extra::room is filled in for you.
using Dress = void (*)(int room, float hour, int day, float seconds, std::vector<roomgl::Extra>& out);
struct Dressed { Dressed(const char* room, Dress f); };
void dress(int room, const std::string& name, float hour, int day, float seconds, std::vector<roomgl::Extra>& out);
// The cards "SHUT" on the doors of a house (things_card.py): marks named shut_*, each with the model of its name. While it is shut and the leaf stands still.
void shut_cards(int room, const std::string& name, std::vector<roomgl::Extra>& out);
Mark mark_of(const std::string& room, const std::string& name);      // Play::mark without a Play
} } }
