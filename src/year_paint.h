// What is printed and painted for the year: the calendar in the lodging, and (year_things.cpp) the posters, boards, bills,
// cards and labels that hang in the streets on their day. All drawn by code: no real party, club, shop or paper.
#pragma once
#include "machine_paint.h"

namespace trmod { namespace paint {
void calendar(Canvas& c);                                  // the card it hangs on: the harbour, a firm's good wishes
void day_page(Canvas& c, int day);                         // one page, with what somebody has pencilled there
void alarm(Canvas& c, float now, float set);               // a clock's face, hours
// Boards and bills: lines parted by |, * before a big one, _ before a small one. Styles: 0 printed, 1 by hand on card, 2 chalk
// on a blackboard, 3 the council, 4 a loud shop, 5 official, 6 the fair, 7 old enamel.
void board(Canvas& c, int style, const wchar_t* text);
void election(Canvas& c, int party);                       // 0..4
void colours(Canvas& c, int which);                        // flags: 0 the city's, 1 the club's, from 2 on a ship's
void washing(Canvas& c, int which);
void chalk(Canvas& c, int which);
void dial(Canvas& c);
void daybook(Canvas& c, int day, int sky);                  // the museum's page of today; sky 0 rain 1 fog 2 snow 3 hot 4 dry
void luggage(Canvas& c, const wchar_t* text);
void her_book(Canvas& c, int which);                       // the covers of the two books by L. Croft: 0 the bell, 1 the post
void window(Canvas& c, int which);                         // the band along the top of a shop window, by month; clear where there is glass
void screen(Canvas& c, int which, float t);                // 0 a harbour far away, 1 a red plain, 2 a new channel, 3 a count
} }
