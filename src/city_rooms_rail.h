// What leaves the post office of Kingsmere: the cards Lara writes to Winston, with her own stamp on them if she has
// drawn one (city_rooms_rail.cpp). Who takes a card keeps it: nothing is remembered here once the level is gone.
#pragma once
#include <cstdint>
#include <string>

namespace trmod {
namespace paint { class Canvas; }
namespace city { namespace rail {
constexpr int kPictures = 3, kLines = 6, kStampW = 20, kStampH = 28;
struct Card {
    uint8_t picture = 0, line = 0;                          // 0..2: the light, the Minster, the pier in the rain; 0..5: what she wrote
    int16_t day = 0;                                        // of 1997, 0 the first; when it went into the box
    float hour = 12;
    bool own = false;                                       // the stamp is hers, else the Postmaster's gull
    uint8_t stamp[70] = {};                                 // 20 x 28 dots, row by row from the upper left, the lowest bit first
    bool dot(int x, int y) const { const int k = y * kStampW + x; return x >= 0 && y >= 0 && x < kStampW && y < kStampH && (stamp[k >> 3] >> (k & 7) & 1); }
};
// Any thread.
bool take(Card& c);                                         // once for every card posted, the oldest first; false: none
int comes(const Card& c);                                   // the day it lies at Home, from eight in the morning
void face(paint::Canvas& c, const Card& q, bool back, bool ko = false);     // 600 x 420: the view, or her words with stamp and postmark
const wchar_t* says(const Card& q, bool ko);                // what she wrote
const wchar_t* thanks(const Card& q, bool ko);              // what Winston has to say about it
// The trains (city_bus.cpp carries her; the ticket and what is painted over the picture come from here). Any thread.
#define ROOMS_RAIL_TICKETS 1
bool ticket(int& train, int& to);                           // train 0 or 1 as in moves_heard(), to 0..7; false: she has none
std::wstring ticket_name(int to, bool ko);
void ticket_used();                                         // the train has left with her
void aboard(int stage);                                     // 0 nothing, 1 the window from within, 2 the dark of the tunnel and what the journey was like
void line(const char* key);                                 // one of the lines of rooms_words_rail.txt, spoken as in a room
// Render thread, over the finished picture and before anything is laid on it: the photo booth of the station looks at the screen.
void over(int width, int height);
} } }
