// The menu's page "Films": every film of ours can be watched again there, in a version one chooses, and the game's own put back in
// its place. The page (film_panel.cpp) knows nothing about films: whoever plays them says what there is, once, by menu_source().
// Until then, or while there are none, the page is not in the menu.
#pragma once

namespace trmod { namespace films {

enum Shown { New, Own, Neither, ShownN };                   // ours, the game's own, straight on without either
enum Watch { Ready, NotSeen, NoLevel, Busy, NoSet, NoCard, NotHere, WatchN };    // can it be watched now, and why not

struct MenuFilm {
    wchar_t title[2][64] = {};                              // English, Korean
    wchar_t where[2][96] = {};                              // when it comes, one short sentence: "On the way into the Caves."
    int shown = New;
    bool has_own = true;                                    // the game has a film of its own there
    int versions = 0, version = -1;                         // -1: as it comes, its own conditions decide
    int watch = Ready;
};

// Asked and called on the menu's thread, while the game waits: no disk, no drawing. film() is false when there is no film i.
struct MenuSource {
    int (*count)();
    bool (*film)(int i, MenuFilm* out);
    void (*version_name)(int i, int version, bool korean, wchar_t* out, int n);
    void (*show)(int i, int shown);                         // both keep it in trr.ini
    void (*version)(int i, int version);
    void (*watch)(int i);                                   // what is set for it (Neither: ours), at the next tick: the menu is closed by then
};
void menu_source(const MenuSource* source);                 // any thread, once; it must last

// ---- for the menu alone
int panel_films();
int panel_rows();
bool panel_started();                                       // a film has just been asked for: the menu goes

}}  // namespace trmod::films
