// What one sees of the machines: from a plain description of their state (Show, written by machines.cpp or by the
// viewer) to parts, pictures, lights, a hand that goes where it is wanted, and words over the picture. Render thread.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include "city_gl.h"
#include "citytape.h"
#include "exchange.h"
#include "machine_kit.h"
#include "teletext.h"

namespace trmod { namespace show {
enum Where : uint8_t { STREET, IN_BOX, AT_BOOK, IN_ROOM, AT_SHOP };
struct Place {
    double x = 0, y = 0, z = 0;
    float yaw = 0;
};    // city units; yaw as a prop's: radians, 0 looks south
enum HandPose : uint8_t { REST, POINT, GRIP, FLAT, PINCH };
struct Hand {
    bool there = false;
    HandPose pose = REST;
    kit::V3 tip;    // where the finger (or the grip) is, in the place's own frame
    float press = 0;                                                  // 0..1 into the thing
    int holds = 0;    // 0 nothing, 1 a coin (+ which << 8), 2 a card (picture << 8), 3 a cassette (number << 8 | side
                      // << 16), 4 a pencil, 5 the pager, 6 a receiver
};
struct Show {
    unsigned serial = 0;                                              // changes with everything
    Where where = STREET;
    // ---- the street
    struct Box { Place at; int index = 0; float door = 0; bool light = false, ringing = false; } box[6];
    int boxes = 0;
    int use = -1;                                                     // which of them she is in
    Place room, shop, door;
    bool room_there = false, shop_there = false;
    float room_door = 0;
    struct Plate { Place at; int street = 0; } plate[10];
    int plates = 0;
    // ---- the telephone of the box
    bool lifted = false;
    char figures[8] = "";
    bool flash = false;
    int card_in = 0;                                                  // picture of the card in the slot
    int coins[8] = {};                                                // on the shelf, from the left; -1 none
    int cards[4] = {};                                                // pictures; 0 none
    int units[4] = {};
    int tray = 0;                                                     // coins in the bowl
    int key = -1;                                                     // held down
    int button = -1;                                                  // 0 card back, 1 speak up
    float book = 0;    // how far the directory leans forward: what is behind it
    int behind = 0;                                                   // exchange::hidden
    int page = 0;                                                     // the left page that lies open
    float turning = 0;                                                // -1..1: a leaf on its way back or on
    int coin_way = -1;                                                // a coin going into the slot: which
    // ---- the lodging
    bool house_lifted = false;
    int house_key = -1;
    int unheard = 0;
    bool answer_on = true, answer_plays = false;
    bool dish = false;                                                // it has been filled
    bool pager_there = true;
    int deck_keys = 0;                                                // bits of tape::Key that are down
    float lid = 0;                                                    // 0..1
    tape::Mechanics reels;
    int cassette = 0, cassette_side = 0;                              // in the machine
    int lying[3] = {};                                                // on the table: cassette, side << 8
    float needle = .3f, volume = .5f;
    int band = 0;                                                     // the station it is tuned to
    float loose = 0;                                                  // tape hanging out, turns
    bool recording = false;
    int remote_key = -1;
    bool remote_up = false;                                           // she holds it
    int day = 87, torn = -1;                                          // the page that shows, and the one just torn off
    float torn_age = 9;                                               // seconds
    float clock = 8, alarm = 7;                                       // hours
    // ---- hand, words
    Hand hand;
    bool gloves = true;
    std::wstring who, words;                                          // a subtitle; words appear as they are said
    float said = 1;                                                   // 0..1
    uint32_t ink = 0xFFF6F2E4;
    std::vector<std::pair<std::wstring, std::wstring>> hint;
    std::wstring note;    // one line that fades: something was taken, noticed
    float note_age = 99;
    bool ko = false;
    bool pager_up = false;                                            // she holds the pager
    std::wstring pager_line;
    float pager_scroll = 0;
    int pager_number = 0, pager_waiting = 0;
    float black = 0;                                                  // the picture goes dark, 0..1
    bool reads = false;                                               // a page or a screen fills it (hud.h, reading)
    // ---- what the pictures need
    std::shared_ptr<const exchange::Exchange> x;                      // a copy of the state, made when it changes
    std::shared_ptr<const teletext::Set> set[2];                      // the lodging's, the shop's
};

bool open(city::Loader gl, const wchar_t* game_dir, std::string& why);
bool ready();
void close();
void draw(const city::View& v, const Show& s, double seconds);        // right after city::draw
void overlay(const Show& s, double seconds, int width, int height);
kit::Mat remote_held();    // the remote control in her hand, in the room's axes
// The frame of a place: its own axes (x along the front, y up, z out of it) to the city's.
kit::Mat frame(const Place& p);
double milliseconds();
} }
