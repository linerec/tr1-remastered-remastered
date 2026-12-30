// What Home knew when she walked out of it, and what has been marked since: a film on the way leaves its flag while she is gone, and the flag has
// to be there when she comes back. It travels with the saves of the stages as lines: w0 or w1, fFLAG, sTALK. Nothing of the game here, so that a
// test can ask.
#pragma once
#include <set>
#include <string>
#include <vector>

namespace trmod { namespace quest {

struct Away {
    bool set = false, back = false, anew = false, watched = false;        // set: she has walked out of Home in this life
    std::set<std::string> flags, seen;
};
inline std::string pack(const Away& a) {
    std::string s = a.set ? a.watched ? "w1\n" : "w0\n" : "";
    for (const auto& f : a.flags) s += "f" + f + "\n";
    for (const auto& t : a.seen) s += "s" + t + "\n";
    return s;
}
inline Away unpack(const std::string& s) {
    Away a;
    for (size_t i = 0; i < s.size();) {
        const size_t e = s.find('\n', i) == std::string::npos ? s.size() : s.find('\n', i);
        const std::string word = s.substr(i + 1, e - i - 1);
        if (s[i] == 'w') { a.set = true; a.watched = word == "1"; }
        else if (s[i] == 'f') a.flags.insert(word);
        else if (s[i] == 's') a.seen.insert(word);
        i = e + 1;
    }
    return a;
}
// A game that began in Peru: she stands behind Winston's gate, the story that opens it is over.
inline void begun_in_peru(Away& a) {
    a.set = a.watched = true;
    for (const char* f : {"museum_seen", "called", "town_clothes", "briefed", "hired", "dressed", "gate_open"}) a.flags.insert(f);
}

// Flags that only a film sets (`sets flag` in laras_home/films), and the stages it leads into. For some hours films watched from the menu set
// them as well, although nobody had gone anywhere: such a flag is taken back when Home is loaded. Whether she has been there asks for this life;
// that the player has finished the old games says nothing about it. `heard`: what is said once because of it, and has to be said again when it is true.
struct FilmFlag { const char* flag; int from, to; const char* heard; };
constexpr FilmFlag kFilmFlags[] = {{"pierre_left", 5, 9, ""}, {"bike_fished", 13, 15, "bike_label"}};
template<class Been> std::vector<FilmFlag> unearned(const std::set<std::string>& flags, const Been& been_in) {
    std::vector<FilmFlag> out;
    for (const FilmFlag& m : kFilmFlags) {
        bool been = false;
        for (int level = m.from; level <= m.to; ++level) been = been || been_in(level);
        if (!been && flags.count(m.flag)) out.push_back(m);
    }
    return out;
}

// A journal of Home written since the story moved to Kingsmere carries this word. In an older one the four favours of the downs, half done, end
// with a letter, because their places are gone. Every other errand goes on where she left it: to call it done without its deeds takes the prize
// away, and what comes after it.
constexpr const char* kKingsmere = "kept_in_kingsmere";
inline bool ends_by_letter(const std::set<std::string>& flags, const std::string& errand) {
    if (flags.count(kKingsmere)) return false;
    for (const char* e : {"wend", "pippin", "bell", "watch"}) if (errand == e) return true;
    return false;
}
// The chase over the roofs in a journal that an earlier build had called done: the dragon and the ticket have to be there to be taken.
inline bool chase_again(const std::set<std::string>& flags, std::set<std::string>& seen) {
    if (!flags.count("dagger_play") || flags.count("dagger_dragon")) return false;
    bool mended = seen.erase("roofs_ticket") > 0;
    if (!flags.count("roofs_taken")) mended = seen.erase("roofs_take") > 0 || mended;
    return mended;
}

} }
