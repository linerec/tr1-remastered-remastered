// The level editor mode (editor.cpp): a free camera over the running level while the game stands still, the walls and
// floors Lara collides with drawn into the picture, picking what is under the pointer and asking about it (a request
// file in trr_editor\inbox; the answer comes back through trr_editor\outbox). [editor] key (F8) turns it on and off
// in a level; [editor] enabled=0 takes it away.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {

void editor_init();                 // once, at start (reads [editor])
bool editor_active();               // the mode is on (any thread)
bool editor_holds_game();           // the control phase must stand still (game thread)
bool editor_owns_window(HWND w);    // w is the editor's prompt window (game_focused() is false for it)
// LookAt (game thread): while the mode is on, the free camera replaces the view (set by editor_frame_tick).
bool editor_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);

// The render thread's side (editor_gl.inl in rock.cpp).
struct EdVtx { float x, y, z; uint32_t rgba; };   // world units (y down); rgba: r in the low byte, straight alpha
struct EdFrame {
    std::vector<EdVtx> tris, lines;     // the walls and floors (rebuilt now and then): 3 / 2 vertices a primitive
    unsigned version = 0;               // changes when tris / lines do
    std::vector<EdVtx> hl_lines;        // this frame's highlights (pointer, selection)
    std::vector<EdVtx> ghost;           // translucent triangles of the active scenery placement
    bool overlay = false, xray = false;
};
// Copies what to draw this frame (tris / lines only when `have_version` differs). False while the mode is off.
bool editor_frame(EdFrame* out, unsigned have_version);
// The projection as drawn (1 / tan of the half angles across and up), for the pointer's rays.
void editor_set_proj(float sx, float sy);
// The HUD: the panel text (lines split by \n; a line starting with \x01 is a heading, \x02 dim, \x03 an answer), its
// version, the pointer in client pixels, and the drag rectangle's other corner (x < 0: none). False while off.
bool editor_hud(std::wstring* text, unsigned* version, int* px, int* py, int* dx, int* dy);
// A screenshot wanted for a request: the path to write (false: none). editor_shot_done once it is written (or not).
bool editor_shot_wanted(std::wstring* path);
void editor_shot_done(bool ok);
// The test channel (testctl.cpp, game thread): on | off | key f8/bq/esc | hold wasd ms | where | cam x y z yaw pitch | ptr x y | click x y [add] |
// drag x0 y0 x1 y1 | overlay 0/1 | xray 0/1 | help 0/1 | weather 0..3 | hour h (-1 the clock) | lara | ask <text> |
// reload | pop [all]
bool editor_test(const char* line);
// F7, or "editor record" in the test channel. Consumed at present.
inline std::atomic<bool>& editor_record_requested() { static std::atomic<bool> request{false}; return request; }
// Every drawn frame, before the draw phase (wheel.cpp): the keys, the camera, the view (game thread).
void editor_frame_tick();
// The level runner (home_flow.inl level(), or proxy.cpp's own wrapper; game thread): a level starts, and once it has
// ended, whether the editor wants the same level again (Ctrl+R, reload in place: the level's files read anew).
void editor_level_starting(int level);
bool editor_reload_take(int level);
bool editor_reload_wanted();   // (the same without taking it)
bool editor_skip_film();   // the runner's opening film: once, right after editor_reload_take said yes

}  // namespace trmod
