// The page "Films" of the menu (film_menu.h): for each film a heading, what is shown in its place, its version if it has any, and a
// button to watch it.
#include "film_menu.h"

#include <algorithm>
#include <atomic>
#include <string>

#include "common.h"
#include "menu_words.h"
#include "quest.h"

namespace trmod { namespace films {
namespace {
std::atomic<const MenuSource*> g_source{nullptr};
std::atomic<bool> g_started{false};

enum What { ROW_SHOWN, ROW_VERSION, ROW_WATCH, ROW_NONE };
struct Row { int film = -1; What what = ROW_NONE; };
Row row_at(int i) {
    const MenuSource* const s = g_source.load();
    if (s && i >= 0) for (int k = 0; k < s->count(); ++k) {
        MenuFilm f;
        if (!s->film(k, &f)) continue;
        const int n = f.versions > 0 ? 3 : 2;
        if (i < n) return {k, i == 0 ? ROW_SHOWN : i == n - 1 ? ROW_WATCH : ROW_VERSION};
        i -= n;
    }
    return {};
}
int turned(int at, int dir, int n) { return n > 0 ? (at + (dir < 0 ? n - 1 : 1)) % n : 0; }

const wchar_t* const kShown[ShownN] = {L"The new film", L"The game's own", L"Straight on"};
const wchar_t* const kWatch[WatchN] = {
    L"Now, as it is set above. Afterwards you are back where you were.",
    L"Once you have seen it in the game, you can watch it here as often as you like.",
    L"Start or load a game first.",
    L"Not in the middle of a scene.",
    L"Its set is not here: copy the folder trr_films into the game's folder 1 as well.",
    L"This graphics card cannot draw its set.",
    L"It plays at Lara's Home. Stand there on your own two feet and choose it again."};
}  // namespace

void menu_source(const MenuSource* source) { g_source.store(source); }
int panel_films() {
    const MenuSource* const s = g_source.load();
    return s ? (std::max)(0, s->count()) : 0;
}
int panel_rows() {
    int n = 0;
    while (n < 60 && row_at(n).what != ROW_NONE) ++n;
    return n;
}
bool panel_started() { return g_started.exchange(false); }

}  // namespace films

void film_panel_row(int i, RockRowInfo* r) {
    using namespace films;
    const MenuSource* const s = g_source.load();
    const Row at = row_at(i);
    MenuFilm f;
    if (!s || at.what == ROW_NONE || !s->film(at.film, &f)) return;
    const bool ko = quest_in_korean();
    // What the row points to has to last until the page is drawn: a few of each, in turn.
    thread_local std::wstring keep[32];
    thread_local unsigned next = 0;
    const auto lasting = [&](std::wstring t) { std::wstring& k = keep[next++ % 32]; k = std::move(t); return k.c_str(); };
    const auto word = [&](const wchar_t* w) { return std::wstring(menu_word(w, ko)); };
    switch (at.what) {
        case ROW_SHOWN:
            r->name = L"Showing";
            r->group = lasting(f.title[ko && f.title[1][0]]);
            r->desc = lasting(f.where[ko && f.where[1][0]] + (L" " + word(L"The new film follows your game: what Lara wears, the season, who came along.")));
            r->kind = 1;
            wcscpy_s(r->value, kShown[(std::max)(0, (std::min)(int(ShownN) - 1, f.shown))]);
            return;
        case ROW_VERSION:
            r->name = L"Version";
            r->desc = L"As it comes: what has happened in your game decides. A version chosen here is shown every time.";
            r->kind = 1;
            r->dim = f.shown != New;
            if (f.version >= 0 && f.version < f.versions) s->version_name(at.film, f.version, ko, r->value, 64);
            else wcscpy_s(r->value, L"As it comes");
            return;
        case ROW_WATCH: {
            const int w = f.watch >= 0 && f.watch < WatchN ? f.watch : int(Busy);
            r->name = L"Watch it again";
            r->desc = kWatch[w];
            r->kind = w == Ready ? 6 : 4;                       // a button only while it does something
            r->dim = w != Ready;
            wcscpy_s(r->value, w == Ready ? L"Watch" : L"Not now");
            if (w == NotSeen) wcscpy_s(r->value, L"Not seen yet");
            if (w == NotHere) wcscpy_s(r->value, L"Not here");
            return;
        }
        default: return;
    }
}

void film_panel_step(int i, int dir) {
    using namespace films;
    const MenuSource* const s = g_source.load();
    const Row at = row_at(i);
    MenuFilm f;
    if (!s || at.what == ROW_NONE || !s->film(at.film, &f)) return;
    if (at.what == ROW_SHOWN) {
        int to = turned(f.shown, dir, ShownN);
        if (to == Own && !f.has_own) to = turned(to, dir, ShownN);
        s->show(at.film, to);
    } else if (at.what == ROW_VERSION) {
        s->version(at.film, turned(f.version + 1, dir, f.versions + 1) - 1);
    } else if (dir == 0 && f.watch == Ready) {
        s->watch(at.film);
        g_started.store(true);
    }
}

}  // namespace trmod
