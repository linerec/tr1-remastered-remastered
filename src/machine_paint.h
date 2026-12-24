// Pictures for the machines, painted with GDI+: notices, keys, cards, the directory, labels, displays. Objects speak English;
// what is said and which keys there are is drawn with everybody else's (hud.h).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "exchange.h"

namespace trmod { namespace paint {
class Canvas {
public:
    Canvas(int w, int h, uint32_t argb = 0);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    int w, h;
    enum Align { LEFT, CENTRE, RIGHT };
    void box(float x, float y, float ww, float hh, uint32_t argb, float round = 0);
    void frame(float x, float y, float ww, float hh, uint32_t argb, float thick, float round = 0);
    void line(float x0, float y0, float x1, float y1, uint32_t argb, float thick);
    void lines(const std::vector<float>& xy, uint32_t argb, float thick);           // x y x y ...
    void shape(const std::vector<float>& xy, uint32_t argb);
    void ring(float cx, float cy, float r, uint32_t argb, float thick, float from = 0, float sweep = 360);
    void disc(float cx, float cy, float rx, float ry, uint32_t argb);
    void oval(float cx, float cy, float rx, float ry, uint32_t argb, float thick);
    void zoom(float k);
    // Text in a box; wraps when wrap is set. Returns the height it took.
    float text(const std::wstring& s, const wchar_t* font, float px, uint32_t argb, float x, float y, float ww,
        Align a = LEFT, bool bold = false, bool italic = false, bool wrap = false, float narrow = 1);
    float width(const std::wstring& s, const wchar_t* font, float px, bool bold = false, bool italic = false);
    void speckle(uint32_t seed, float much);                                        // paper, print, wear
    void turn(float degrees, float cx, float cy);                                   // for what is drawn next
    void picture(void* bitmap, float x, float y);                                   // a GDI+ bitmap
    const std::vector<uint32_t>& rgba();                                            // r in the low byte, straight alpha
private:
    void* bitmap_ = nullptr;
    void* g_ = nullptr;
    std::vector<uint32_t> out_;
};
void ripple(Canvas& c, float cx, float cy, float size, uint32_t argb);              // the mark of Kingsmere Telephones

using exchange::Exchange;
void sign(Canvas& c, bool long_side);                       // TELEPHONE, from behind lit
void notice(Canvas& c, const Exchange& x, int box);         // how to call, and which box this is
void plan(Canvas& c, float x, float z, float span, bool here,
    const char* mark = nullptr);    // streets round a spot (blocks), as printed
void phone_face(Canvas& c, int number);                     // what is printed on the steel
void keys(Canvas& c);                                       // four across, three down: 1 to 9 * 0 #
void figures(Canvas& c, const char* text, bool dim, uint32_t on);   // lit figures of seven strokes
void coin(Canvas& c, int which);
void card(Canvas& c, int picture);                          // a phonecard's front
void card_back(Canvas& c, int units, int of);
void advert(Canvas& c, int which);                          // a card in the window of a box
void cover(Canvas& c);                                      // the directory
int directory_pages(const Exchange& x);
void directory(Canvas& c, const Exchange& x, int page);     // one page of it
void cassette(Canvas& c, const std::wstring& label, int which, int side);
void pager(Canvas& c, const Exchange& x, const std::wstring& line, float scroll, bool lamp, int number, int waiting);
void wallpaper(Canvas& c);
void plate(Canvas& c, const char* street);                  // a street's name plate
void fascia(Canvas& c, const std::wstring& name, uint32_t ground, uint32_t ink);
void sheet(Canvas& c, const std::wstring& title, const std::vector<std::wstring>& lines,
    bool hand);    // a leaf from a pad, a printed sheet
}  }  // namespace trmod::paint
