// "Tell us": F2, or the TRR menu's row. A small window for a few words, then a page on this PC that shows all that would be
// sent; the player sends it from there. The DLL that may go online also has a button that sends it at once. Nothing
// leaves the PC by itself.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <string>

namespace trmod {
namespace report {
// The window while it is open. Hooks, so that the menu's test needs no more than this header; install() sets them.
inline std::atomic<HWND>& window() { static std::atomic<HWND> w{nullptr}; return w; }
inline void (*&ask())() { static void (*f)() = nullptr; return f; }        // the menu thread, which has a message loop
inline void (*&look())() { static void (*f)() = nullptr; return f; }       // keeps a picture of the game as it is now

enum Kind { Bug, Better, Idea, Story, Feature, Kinds };
struct Draft { Kind kind = Bug; std::wstring text; std::string facts, log, bmp; bool korean = false; std::string sent; };   // sent: its number
std::string clean(std::string s);                          // no user name, no folders of this PC
std::string page(const Draft& d);                          // the page (UTF-8)
std::string form(const Draft& d, const std::string& jpeg, std::string& boundary);   // the same for the server (server/report)
void install();
}  // namespace report
}  // namespace trmod
