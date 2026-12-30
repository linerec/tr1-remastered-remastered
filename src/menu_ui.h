// The TRR menus' look (menu_draw.cpp): what menu.cpp decides is put in a View, and render() paints the whole overlay
// for it. Nothing here reads the game or the settings.
#pragma once
#include <cstdint>

namespace trmod {
namespace ui {

enum Screen { S_NONE, S_START, S_CUSTOMIZE, S_CHEATS, S_ROCK, S_HUB };

constexpr int kMaxFeatures = 20;
constexpr int kMaxCheats = 80;
constexpr int kMaxRockRows = 64;
constexpr int kMaxHub = 10;

// A row of the TRR menu (F11): one panel it opens.
struct HubRow {
    const wchar_t* name;
    const wchar_t* desc;      // one line: what is in it (or, when it cannot open, why not)
    const wchar_t* key;       // the key that opens it from the TRR menu, shown beside the name (null: none)
    wchar_t status[48];       // how it stands now, on the right (blank: nothing)
    int accent;               // the colour of the panel it opens: 0 gold, 1 moss, 2 crimson
    bool gap;                 // a hairline and a little room before it
    bool enabled;             // false: greyed, it cannot be chosen
    bool hidden;              // not drawn at all: there is nothing of it here
};

// A row of the Graphics / World panel (rock.cpp fills it).
struct RockRow {
    const wchar_t* name;
    const wchar_t* group;     // a heading before it (null: none)
    int kind;                 // 0 switch, 1 choice  < value >, 2 a value with a bar, 3 opens a panel  value >, 4 value,
                              // 5 a text field, 6 a button
    bool on;
    float frac;               // the bar: 0..1
    wchar_t value[64];
    bool secret, dim;         // a text typed unseen; a value shown faded
};

struct Feature {
    const wchar_t* name;
    const wchar_t* group;     // the group header it sits under (a new header where it changes)
    const wchar_t* desc;      // shown on the right while it is selected
    const wchar_t* meta_key[2];
    wchar_t meta_val[2][64];
    bool on;                  // as the switch shows it (the draft)
    bool changed;             // differs from when the panel opened
    bool independent;         // session setting: stays active under Classic too (not dimmed when !master)
};

struct Cheat {
    const wchar_t* name;
    bool on;
    bool action;              // a one-press row (GIVE), not a switch
    const wchar_t* button = nullptr;
    const wchar_t* group = nullptr;     // a heading over it
};

struct View {
    Screen screen = S_NONE;
    bool in_level = false;    // the game behind is a level (a lighter veil) rather than the title screen
    // start screen
    int start_sel = 1;        // 0 Classic, 1 TRR, 2 Customize
    int features_on = 0, features_total = 0;
    // customize
    bool master = true, master_changed = false;
    int sel = -1;             // -1 the TRR switch, else a feature
    int n = 0;
    Feature f[kMaxFeatures] = {};
    // cheats
    int cheat_sel = 0, cheat_n = 0;
    int cheat_page = 0;               // 0 the cheats, 1 the places of Kingsmere (warps.h), 2 the driving checkpoints
    Cheat c[kMaxCheats] = {};
    const wchar_t* cheat_key = L"F11";
    // the TRR menu (F11)
    int hub_sel = 0, hub_n = 0;
    HubRow hub[kMaxHub] = {};
    // graphics (panel 0), world (1), the weather (2), the AI companion (3), Kingsmere (4)
    int rock_panel = 0;
    int rock_sel = 0, rock_n = 0;
    int rock_anchor = 0;              // the row the list scrolls to keep in view (the keys' selection; the mouse wheel)
    int edit_row = -1;                // a text row being typed in, its text so far (dots for a key)
    wchar_t edit_text[320] = L"";
    bool edit_caret = true;
    bool edit_all = false;            // Ctrl+A: what is typed next replaces it all
    RockRow rock[kMaxRockRows] = {};
    const wchar_t* rock_desc = L"";   // the selected row's description
    bool rock_back = false;           // Graphics: Esc goes back (opened from Customize / the start screen); World: always
    bool graphics_key = false;        // G opens Graphics (start screen, Customize): shown there
    const wchar_t* version = L"";   // "TRR  v..." (Customize, top right; package.ps1 looks for it in the DLL)
    // the shaders, while copies are compiled or loaded (every screen, at the bottom): -1 none, else as ShaderProgress
    int shader_state = -1, shader_pct = 0, shader_eta = 0;
};

// Paints the overlay for v into a w x h top-down 32-bit buffer of premultiplied BGRA (UpdateLayeredWindow's format),
// all of it (transparent where nothing is). False when GDI+ is not there.
bool render(const View& v, void* bits, int w, int h);

// The mouse: what the last render() put where (in its pixels). A click on the keys line presses that key.
enum KeyId { KEY_NONE, KEY_ESC, KEY_R, KEY_G, KEY_W, KEY_H, KEY_A, KEY_CHEATS };
enum HitWhat { HIT_NONE, HIT_PANEL, HIT_ROCK, HIT_FEATURE, HIT_MASTER, HIT_CHEAT, HIT_CARD, HIT_CUSTOMIZE_LINK,
               HIT_GRAPHICS_LINK, HIT_KEY, HIT_HUB };
enum HitPart { PART_ROW, PART_LESS, PART_MORE, PART_BAR };
struct Hit {
    int what = HIT_NONE, index = -1, part = PART_ROW;
    float x0 = 0, x1 = 0;     // PART_BAR: the bar's ends
};
Hit hit_at(float x, float y);
bool hit_find(int what, int index, int part, float* x, float* y);   // the middle of such a place (the offline test)
// The mouse pointer drawn into a size x size premultiplied BGRA buffer (its tip at 1, 1).
bool render_pointer(void* bits, int size);

// For the offline test: the buffer drawn over a picture (a game screenshot, scaled to w x h), saved as PNG.
bool save_png_over(const void* bits, int w, int h, const wchar_t* background, const wchar_t* path);

}  // namespace ui
}  // namespace trmod
