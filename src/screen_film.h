// A film of what the player really sees: the monitor's own picture where the game's window is, as the desktop shows it (after
// the driver, the compositor and whatever else works on it), not a copy from inside the game. H.264 in an .mp4, at most
// 2560 wide, every picture the monitor got, up to a minute. Nothing is recorded unless asked for, only the window's
// own rectangle is, and it stays in the game's folder.
#pragma once
#include <windows.h>

namespace trmod { namespace film {
bool start(HWND window, const wchar_t* path);   // false: it runs already
void stop();                                    // the file is closed by its own thread a moment later
bool running();
int  outcome();                                 // of the last film: 0 none yet or still running, 1 saved, -1 not
} }
