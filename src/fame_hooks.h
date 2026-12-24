// Where Lara's fame comes into files that also stand alone in tests (teletext.cpp, citytape.cpp): null until the city has opened.
#pragma once
#include <atomic>
#include <string>

namespace trmod { namespace fame {
struct Item { std::wstring en, ko; };
enum What : int { OnText, OnSet, OnWireless };             // a page of the text service; what the newsreader says at half past six; the morning's talk
struct Hooks { std::atomic<bool (*)(int day, float hour, int what, unsigned which, Item& out)> news{nullptr}; };      // day of the year
inline Hooks& hooks() { static Hooks h; return h; }
inline bool news(int day, float hour, int what, unsigned which, Item& out) { const auto f = hooks().news.load(); return f && f(day, hour, what, which, out); }
inline std::string ascii(const std::wstring& s) { std::string o; o.reserve(s.size()); for (const wchar_t c : s) o += c > 0 && c < 127 ? char(c) : '?'; return o; }
} }
