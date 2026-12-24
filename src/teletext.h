// Meretext: pages of 40 by 24 letters hidden in Kingsmere's television picture, sent one after another for ever. A set
// does not ask for a page, it waits until the page comes past. The screen follows the rules of the time (a change of
// colour costs a place, eight colours, blocks of two by three, flash, conceal, double height), so the pages look right.
// Pure: test/teletext_test.cpp.
#pragma once
#include "exchange.h"

namespace trmod { namespace teletext {
using exchange::Exchange;

constexpr int kCols = 40, kRows = 25, kCellW = 12, kCellH = 20, kWide = kCols * kCellW, kHigh = kRows * kCellH;
struct Grid { uint8_t c[kRows][kCols]; };                 // row 0 is the header
int subpages(const Exchange& x, int page);                // 0: no such page
Grid compose(const Exchange& x, int page, int sub);       // rows 1..24
extern int overflowed;    // letters that did not fit since the start, and where (for the test)
extern std::string overflowing;
struct Story { std::string title, body[6]; };
Story headline(const Exchange& x, int i, bool aloud = false);   // what page 101 leads with; aloud: as the newsreader has it, who names no street
std::string tv_line(const Exchange& x, int channel, int i);   // what is being said on a channel
exchange::Voice tv_voice(int channel);

constexpr double kPagesASecond = 25;
constexpr int kSlots = 400;                               // one round of the transmitter: 16 seconds

class Set {                                               // one television
public:
    enum Mode : uint8_t { Picture, Text, Mix };
    // 0-9; t text, h hold, r reveal, s size, m mix, R G Y B the coloured keys, + - channel, p power
    void press(char key);
    void tick(const Exchange& x, double dt);
    void paint(const Exchange& x, uint32_t* rgba) const;  // kWide x kHigh, r in the low byte
    bool on = true;
    int channel = 1;
    double quality = 1;                                   // reception 0..1
    // The recorder under the set (machine_video.h): with a cassette in it there is a sixth channel, on 0 or 6.
    static constexpr int kVideo = 6;
    int film = -1;
    double film_at = 0;                                   // seconds into it; it runs while somebody looks
    void cassette(int f);                                 // -1: taken out
    bool video() const { return film >= 0 && channel == kVideo; }
    Mode mode() const { return mode_; }
    int page() const { return page_; }                    // the one asked for
    int shown() const { return shown_; }                  // the one on the screen, 0 none yet
    int sub() const { return sub_; }
    bool waiting() const { return waiting_; }
    bool held() const { return hold_; }
    bool snow(const Exchange& x) const;                   // nothing on this channel
    bool closed(const Exchange& x) const;                 // gone to bed
    std::string saying(const Exchange& x) const;          // for the loudspeaker and page 888
    std::string clicks;                                   // keys that went down, for the sound
private:
    Mode mode_ = Picture;
    int page_ = 100, shown_ = 0, sub_ = 0, want_sub_ = 0;
    std::string typed_;
    double age_ = 0, typed_age_ = 0, dwell_ = 0, shown_age_ = 0, clock_ = 0;
    bool waiting_ = false, hold_ = false, reveal_ = false;
    int size_ = 0;
    Grid grid_ = {};
    void ask(int page);
};
int slot_page(const Exchange& x, int slot);               // what goes out in this slot
void picture(const Exchange& x, const Set& s, double t, uint32_t* rgba);
extern const uint32_t* (*film_frame)(int film, double seconds, bool& over);        // videotape::frame, if there is one
}  }  // namespace trmod::teletext
