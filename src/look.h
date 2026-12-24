// The one look of everything the mod writes over the game (docs/SCREEN.md): colours, sizes, plates, key caps, and lines of
// text with keys in them. Drawn with GDI+ into premultiplied 32-bit pictures, for whichever window or texture wants them.
//
// Measures are those of a picture 1080 lines high; Page scales them. Nothing a player has to read is smaller than Small.
#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <string>
#include <vector>

#include "keys.h"

namespace trmod {
namespace look {

// ---- colours, 0xRRGGBB
constexpr uint32_t Ground = 0x101B24;     // the plates (the map's column)
constexpr uint32_t Paper = 0xF5F0E0;      // what is read
constexpr uint32_t Soft = 0xB4C0C6;       // what is beside it: hints, prices, the second line
constexpr uint32_t Faint = 0x75838C;      // what cannot be chosen now
constexpr uint32_t Gold = 0xF0C86E;       // names, what is chosen, what has her keys
constexpr uint32_t Mint = 0x63E1CC;       // the way, the companion: what is alive
constexpr uint32_t Red = 0xE8795C;        // loss, too late
constexpr int Plate = 212, Quiet = 184;   // how dense: a panel, words over the picture
// ---- sizes
constexpr float Small = 24, Body = 29, Speech = 34, Name = 26, Head = 34;
constexpr float Margin = 54;              // 5 %: televisions cut the edge off
// ---- places (from the top of the 1080 lines)
constexpr float SpeechFoot = 938;         // the words of whoever speaks end here, whatever else is up
constexpr float PromptMiddle = 992;       // and the one line of keys stands under them
constexpr float LowFoot = 992, LowMiddle = 1029;      // both while something to read fills the picture (hud::reading): under hud::kReadFoot

enum Face { Text, Strong };

// The families for a language: ko, or a face the language file names (blank: ours).
struct Faces { Gdiplus::FontFamily* text = nullptr; Gdiplus::FontFamily* strong = nullptr; bool strong_is_bold = false; };
Faces faces(bool korean, const wchar_t* named = L"");
bool ready();                             // GDI+ is there

struct Page {
    Gdiplus::Graphics* g = nullptr;
    Faces f;
    float s = 1, ox = 0, oy = 0;          // a point of the 1920 x 1080 to a pixel
    float a = 1;                          // everything drawn is as dense as this
    float left = 0, top = 0, right = 1920, bottom = 1080;      // the picture's own edges: beyond the 1920 x 1080 when it is not 16:9
    Gdiplus::RectF* reach = nullptr;      // set: nothing is drawn, this grows round all of it (in pixels)
    float X(float x) const { return ox + x * s; }
    float Y(float y) const { return oy + y * s; }
};
// Page for a w x h game picture, its first line being line `top` of it. The 1920 x 1080 stand in the middle.
Page page(Gdiplus::Graphics& g, int w, int h, int top, bool korean, const wchar_t* named = L"");
void prepare(Gdiplus::Graphics& g);

Gdiplus::Color rgb(uint32_t c, float alpha = 1);
void box(const Page& p, float x, float y, float w, float h, uint32_t c, float alpha, float round = 0);
void frame(const Page& p, float x, float y, float w, float h, uint32_t c, float alpha, float round, float thick);
// A plate: ground, and a gold line along its top when it has her keys.
void plate(const Page& p, float x, float y, float w, float h, int dense = Plate, bool has_keys = false);

// Text in one line. A word in braces is a key. cy: the middle of the line. Returns its width.
float width(const Page& p, const std::wstring& t, float size, Face face = Text);
float line(const Page& p, const std::wstring& t, float x, float cy, float size, uint32_t c, float alpha = 1, Face face = Text);
float centred(const Page& p, const std::wstring& t, float cx, float cy, float size, uint32_t c, float alpha = 1, Face face = Text);
float right(const Page& p, const std::wstring& t, float x, float cy, float size, uint32_t c, float alpha = 1, Face face = Text);
// The same, made smaller (never under Small) and then cut with an ellipsis, so that it fits.
float fitted(const Page& p, const std::wstring& t, float x, float cy, float wide, float size, uint32_t c, float alpha = 1, Face face = Text, int align = -1);
// Lines no wider than that. most: no more than so many, the last with an ellipsis (0: all). Breaks at spaces, else inside a word.
std::vector<std::wstring> wrap(const Page& p, const std::wstring& t, float size, float wide, int most = 0, Face face = Text);

// Lines of about one length: no word left alone on the last. As many lines as wrap() needs.
std::vector<std::wstring> level(const Page& p, const std::wstring& t, float size, float wide, int most = 0, Face face = Text);

float cap_width(const Page& p, const keys::Cap& c, float high);
void cap(const Page& p, const keys::Cap& c, float x, float cy, float high, float alpha = 1);

// For a test: where plates have been put (in pixels), when this is set.
extern std::vector<Gdiplus::RectF>* plates_seen;

}  // namespace look
}  // namespace trmod
