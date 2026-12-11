// The TRR menus' look (menu_draw.cpp): what menu.cpp decides is put in a View, and render() paints the whole overlay
// for it. Nothing here reads the game or the settings.
#pragma once
#include <cstdint>

namespace trmod {
namespace ui {

enum Screen { S_NONE, S_START, S_CUSTOMIZE, S_CHEATS, S_ROCK };

constexpr int kMaxFeatures = 16;
constexpr int kMaxCheats = 12;
constexpr int kMaxRockRows = 64;

// A row of the Graphics / World panel (rock.cpp fills it).
struct RockRow {
    const wchar_t* name;
    const wchar_t* group;     // a heading before it (null: none)
    int kind;                 // 0 switch, 1 choice  < value >, 2 a value with a bar, 3 opens World  value >

    bool on;
    float frac;               // the bar: 0..1
    wchar_t value[40];
};

struct Feature {
    const wchar_t* name;
    const wchar_t* group;     // the group header it sits under (a new header where it changes)
    const wchar_t* desc;      // shown on the right while it is selected
    const wchar_t* meta_key[2];
    wchar_t meta_val[2][64];
    bool on;                  // as the switch shows it (the draft)
    bool changed;             // differs from when the panel opened
};

struct Cheat {
    const wchar_t* name;
    bool on;
    bool action;              // a one-press row (GIVE), not a switch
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
    Cheat c[kMaxCheats] = {};
    const wchar_t* cheat_key = L"F11";
    // graphics (panel 0) and world (panel 1)
    int rock_panel = 0;
    int rock_sel = 0, rock_n = 0;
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

// For the offline test: the buffer drawn over a picture (a game screenshot, scaled to w x h), saved as PNG.
bool save_png_over(const void* bits, int w, int h, const wchar_t* background, const wchar_t* path);

}  // namespace ui
}  // namespace trmod
