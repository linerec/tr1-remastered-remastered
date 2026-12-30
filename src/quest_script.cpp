// The .quest files (docs/QUESTS.md): an INI-like text, one [section] per NPC, zone, barrier or talk. This file reads
// them into a quest::Script, applies language files over them, and answers the questions the game side asks: do these
// conditions hold, which talk plays now. It does not touch the game, so the offline test (test/quest_test.cpp) runs
// all of it.
#define NOMINMAX   // std::min / std::max, not the windows.h macros
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

#include "almanac.h"
#include "city_people.h"
#include "quest.h"
#include "own_things.h" // JOY account
#include "quest_logic.h"
#include "regions.h"
#include <map>

namespace trmod {
namespace quest {

const CameraCut* camera_cut(const Talk& talk, int line, int ms, double frame[6]) {
    for (auto it = talk.cuts.rbegin(); it != talk.cuts.rend(); ++it) {
        if (it->line != line || it->at > ms) continue;
        const double t = std::min(1., double(ms - it->at) / it->duration);
        const double u = t*t*(3. - 2.*t);
        for (int i = 0; i < 6; ++i) frame[i] = it->from[i] + u * (it->to[i] - it->from[i]);
        return &*it;
    }
    return nullptr;
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != '\t') ++j;
        if (j > i) out.push_back(s.substr(i, j - i));
        i = j;
    }
    return out;
}

// A value without a trailing comment (" ; ..." or " # ..."), for the keys that are not text.
std::string uncomment(const std::string& v) {
    for (size_t i = 0; i < v.size(); ++i)
        if ((v[i] == ';' || v[i] == '#') && (i == 0 || v[i - 1] == ' ' || v[i - 1] == '\t')) return trim(v.substr(0, i));
    return v;
}

bool number(const std::string& w, double* out) {
    if (w.empty()) return false;
    char* end = nullptr;
    const double d = strtod(w.c_str(), &end);
    if (!end || *end || !std::isfinite(d)) return false;
    *out = d;
    return true;
}

bool integer(const std::string& w, int* out) {
    double d;
    if (!number(w, &d) || d < INT_MIN || d > INT_MAX || d != static_cast<double>(static_cast<int>(d))) return false;
    *out = static_cast<int>(d);
    return true;
}

bool yes(const std::string& v, bool* out) {
    const std::string l = lower(v);
    if (l == "yes" || l == "true" || l == "1" || l == "on") { *out = true; return true; }
    if (l == "no" || l == "false" || l == "0" || l == "off") { *out = false; return true; }
    return false;
}

// Text as written: "\n" starts a new line in the box.
std::wstring text_of(const std::string& v) {
    std::string t;
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i] == '\\' && i + 1 < v.size() && v[i + 1] == 'n') {
            t += '\n';
            ++i;
        } else {
            t += v[i];
        }
    }
    return widen(t);
}

bool identifier(const std::string& value,size_t limit){
    return !value.empty() && value.size()<=limit &&
        value.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string::npos;
}

struct Parser {
    int phase=-1;
    Script& s;
    std::string file;
    bool lang;
    int line = 0;
    int level = -1;
    enum Sec { kNone, kQuest, kStrings, kLara, kNpc, kZone, kBarrier, kItem, kTalk, kMemory, kOccasion, kChat, kErrand, kStage, kWalk, kWatch, kCar, kProp, kSkip } sec = kNone;
    int idx = -1;                 // the element of the section (base file), or the one a language section replaces
    bool lang_said = false;       // this language section has replaced the talk's lines already
    int lang_note = 0;            // notes replaced so far in this language section
    int lang_hello = 0, lang_row = 0, lang_bye = 0;     // lines of a [chat] replaced so far
    std::vector<std::string> lang_moves;
    std::vector<std::string> lang_words;   // the gestures of the lines it replaces, which the translation keeps

    Parser(Script& s_, const std::string& f, bool l) : s(s_), file(f), lang(l) {}

    void problem(const char* fmt, ...) {
        char buf[400];
        va_list a;
        va_start(a, fmt);
        vsnprintf(buf, sizeof buf, fmt, a);
        va_end(a);
        char where[300];
        snprintf(where, sizeof where, "%s:%d: ", file.c_str(), line);
        s.problems.push_back(std::string(where) + buf);
    }

    bool conds(const std::string& v, std::vector<Cond>* out) {
        size_t i = 0;
        while (i <= v.size()) {
            size_t j = v.find(',', i);
            if (j == std::string::npos) j = v.size();
            std::string t = lower(trim(v.substr(i, j - i)));
            i = j + 1;
            if (t.empty()) continue;
            Cond c;
            if (t[0] == '!') {
                c.neg = true;
                t = trim(t.substr(1));
            } else if (t.compare(0, 4, "not ") == 0) {
                c.neg = true;
                t = trim(t.substr(4));
            }
            const std::vector<std::string> w = words(t);
            if (w.size()==2 && w[0]=="owns") { // JOY account
                const auto p=w[1].find(':');
                c.kind=Cond::kOwns;
                c.arg=w[1].substr(0,p);
                if(!account::find(c.arg) || (p!=std::string::npos && (!integer(w[1].substr(p+1),&c.count) || c.count<1 || c.count>65535))){
                    problem("unknown equipment or step '%s'",w[1].c_str());return false;
                }
            } else if (w.size()==1 && w[0].compare(0,7,"money>=")==0) {
                c.kind=Cond::kMoney;
                if(!integer(w[0].substr(7),&c.count) || c.count<0 || c.count>20000000){
                    problem("bad price '%s'",w[0].c_str());return false;
                }
            } else if (w.size() == 2 && w[0] == "has") {
                c.kind = Cond::kHas;
                c.arg = w[1];
                if (item_object(c.arg) < 0) problem("unknown item '%s'", c.arg.c_str());
            } else if (w.size() == 2 && w[0] == "seen") {
                c.kind = Cond::kSeen;
                c.arg = w[1];
            } else if (w.size() == 2 && w[0] == "finished") {
                c.kind = Cond::kFinished;
                c.arg = w[1];
                if (chapter_number(c.arg) < 0) problem("no chapter '%s'", c.arg.c_str());
            } else if (w.size() >= 2 && w[0] == "is") {
                c.kind = Cond::kIs;
                c.arg = t.substr(t.find(w[1], 2));
                if (state_of(c.arg).what == State::Unknown) problem("nothing says whether it is '%s'", c.arg.c_str());
            } else if (w.size() == 1) {
                c.kind = Cond::kFlag;
                c.arg = w[0];
            } else {
                problem("cannot read the condition '%s' (a flag, has <item>, seen <talk>, finished <chapter> or is <state>, each may start with !)",
                        t.c_str());
                return false;
            }
            out->push_back(c);
        }
        return true;
    }

    // "<x> <z> [facing]" from word i on: blocks, then degrees (0 = +z, 90 = +x).
    bool place(const std::vector<std::string>& w, size_t i, Action* a, const char* usage) {
        if (!number(w[i], &a->x) || !number(w[i + 1], &a->z)) {
            problem("%s: x and z in blocks", usage);
            return false;
        }
        if (w.size() == i + 3) {
            if (!number(w[i + 2], &a->deg)) {
                problem("%s: facing in degrees (0 = +z, 90 = +x)", usage);
                return false;
            }
            a->has_deg = true;
        }
        return true;
    }

    bool action(const std::string& v, Action* a) {
        std::vector<std::string> w = words(v);
        if (w.empty()) return false;
        const std::string verb = lower(w[0]);
        if (verb != "note") w = words(uncomment(v));
        if (verb == "cue" && w.size() == 3) {
            if (!integer(w[2], &a->count) || a->count < 0 || a->count > 3600000) {
                problem("cue: sound id and milliseconds (0 to 3600000)");
                return false;
            }
            a->kind = Action::kCue;
            a->arg = lower(w[1]);
            return true;
        }
        if ((verb == "sound" || verb == "stop_sound") && w.size() == 2) {
            a->kind = verb == "sound" ? Action::kSound : Action::kStopSound;
            a->arg = lower(w[1]);
            return true;
        }
        if (verb == "look" && (w.size() == 4 || w.size() == 5)) {
            a->kind = Action::kLook;
            if (!number(w[1], &a->x) || !number(w[2], &a->z) || !number(w[3], &a->y) ||
                std::fabs(a->x) > 100000 || std::fabs(a->z) > 100000 || std::fabs(a->y) > 100000000 ||
                (w.size() == 5 && !number(w[4], &a->seconds)) || a->seconds <= 0 || a->seconds > 60) {
                problem("look: x z (blocks) y (units) [seconds, >0 to 60]");
                return false;
            }
            return true;
        }
        if ((verb == "set" || verb == "clear") && w.size() == 2) {
            a->kind = verb == "set" ? Action::kSet : Action::kClear;
            a->arg = lower(w[1]);
            return true;
        }
        if ((verb == "give" || verb == "take") && (w.size() == 2 || w.size() == 3)) {
            a->kind = verb == "give" ? Action::kGive : Action::kTake;
            a->arg = lower(w[1]);
            if (item_object(a->arg) < 0) problem("unknown item '%s'", a->arg.c_str());
            if (w.size() == 3 && (!integer(w[2], &a->count) || a->count < 1 || a->count > 99)) {
                problem("%s: a count of 1 to 99", verb.c_str());
                return false;
            }
            return true;
        }
        if (verb == "car" && w.size() == 3 && (lower(w[2]) == "tries" || lower(w[2]) == "starts" || lower(w[2]) == "goes")) {
            a->kind = Action::kCar;
            a->arg = lower(w[1]);
            a->gesture = lower(w[2]);
            return true;
        }
        if (verb == "film" && w.size() == 2) {
            a->kind = Action::kFilm;
            a->arg = lower(w[1]);
            return true;
        }
        if (verb == "put" && w.size() == 6 && lower(w[1]) == "lara") {
            a->kind = Action::kPut;
            a->arg = "lara";
            a->has_deg = true;
            if (number(w[2], &a->x) && number(w[3], &a->z) && number(w[4], &a->y) && number(w[5], &a->deg) && std::fabs(a->y) < 32000) return true;
            problem("put lara <x> <z> <y> <facing>: blocks, units, degrees");
            return false;
        }
        if ((verb == "walk" || verb == "move") && (w.size() == 4 || w.size() == 5)) {
            a->kind = verb == "walk" ? Action::kWalk : Action::kMove;
            a->arg = lower(w[1]);
            return place(w, 2, a, verb == "walk" ? "walk <lara or npc> <x> <z> [facing]" : "move <lara or npc> <x> <z> [facing]");
        }
        if (verb == "turn" && w.size() == 3) {
            a->kind = Action::kTurn;
            a->arg = lower(w[1]);
            if (!number(w[2], &a->deg)) {
                problem("turn <lara or npc> <degrees>");
                return false;
            }
            a->has_deg = true;
            return true;
        }
        if (verb == "anim" && w.size() == 3) {
            a->kind = Action::kAnim;
            a->arg = lower(w[1]);
            if (!integer(w[2], &a->count)) {
                a->gesture = lower(w[2]);
            } else if (a->count < 0 || a->count > 2000) {
                problem("anim <lara or npc> <animation>: a gesture, Lara's animation number, or one of the NPC's from "
                        "its first");
                return false;
            }
            return true;
        }
        if (verb == "wait" && w.size() == 2) {
            a->kind = Action::kWait;
            if (integer(w[1], &a->count)) {
                if (a->count < 0 || a->count > 60000) {
                    problem("wait: 0 to 60000 milliseconds");
                    return false;
                }
            } else {
                a->arg = lower(w[1]);   // lara or an NPC: until it stands still
            }
            return true;
        }
        if (verb == "journey" && w.size() == 2) {
            a->arg = lower(w[1]);
            if (const int r = regions::find(a->arg); a->arg == "home" || (r >= 0 && regions::k_regions[r].open && regions::k_regions[r].way == regions::Ship)) { a->kind = Action::kJourney; return true; }
        }
        if (verb == "befriend" && w.size() == 2) {
            a->kind = Action::kBefriend;
            a->arg = lower(w[1]);
            return true;
        }
        if ((verb == "record" || verb == "best") && w.size() == 2) {        // (best: only told, nothing new is written)
            a->kind = Action::kRecord;
            a->arg = lower(w[1]);
            const int r = regions::find(a->arg);
            const bool known = r >= 0 && regions::k_regions[r].open;
            if (verb == "best") a->arg.insert(0, 1, '=');
            if (known) return true;
        }
        if (verb=="buy" && w.size()==2 && account::find(lower(w[1]))) { // JOY account
            a->kind=Action::kBuy;a->arg=lower(w[1]);return true;
        }
        if (verb == "pay" && w.size() == 2 && integer(w[1], &a->count) && a->count >= 1 && a->count <= 1000) {
            a->kind = Action::kPay;
            return true;
        }
        if(verb=="chapter" && w.size()==2 && (w[1]=="cafe" || w[1]=="briefing" || w[1]=="caves" || w[1]=="wall")){
            a->kind=Action::kChapter;
            a->arg=w[1];
            return true;
        }
        if (verb == "fade" && w.size() == 4 && lower(w[3]) == "on") { a->on = true; w.pop_back(); }     // and go on meanwhile
        if (verb == "fade" && (w.size() == 2 || w.size() == 3)) {
            a->kind = Action::kFade;
            const std::string dir = lower(w[1]);
            if (dir != "in" && dir != "out") {
                problem("fade in|out [milliseconds]");
                return false;
            }
            a->in = dir == "in";
            a->count = 600;
            if (w.size() == 3 && (!integer(w[2], &a->count) || a->count < 0 || a->count > 10000)) {
                problem("fade: 0 to 10000 milliseconds");
                return false;
            }
            return true;
        }
        if (verb == "outfit" && w.size() == 2) {
            a->kind = Action::kOutfit;
            a->arg = lower(w[1]);
            a->count = outfit_number(a->arg);
            if (a->count < 0) {
                problem("outfit: classic, gym, bloody or 1..14 (Lara's HD outfits)");
                return false;
            }
            return true;
        }
        if ((verb == "open" || verb == "close") && w.size() == 2) {
            a->kind = verb == "open" ? Action::kOpen : Action::kClose;
            a->arg = lower(w[1]);
            return true;
        }
        if (verb == "note" && w.size() >= 2) {
            a->kind = Action::kNote;
            a->text = text_of(trim(v.substr(v.find(w[0]) + w[0].size())));
            return true;
        }
        if (verb == "play" && w.size() == 2) {
            a->kind = Action::kPlay;
            a->arg = lower(w[1]);
            return true;
        }
        problem("cannot read the action '%s' (set, clear, give, take, walk, turn, move, anim, wait, fade, outfit, open, "
                "close, note, play, sound, cue, stop_sound, look, chapter, journey, befriend, pay, record)", v.c_str());
        return false;
    }

    // What an [occasion] says of its time.
    static int day_named(const std::string& w) {
        static const char* const name[] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun", "holiday"};
        for (int i = 0; i < 8; ++i) if (w == name[i]) return 1 << i;
        return w == "weekdays" ? 31 : w == "weekend" ? 96 : 0;
    }
    static bool date_named(const std::string& w, int* out) {
        int m = 0, d = 0;
        if (w.size() != 5 || w[2] != '-' || !integer(w.substr(0, 2), &m) || !integer(w.substr(3), &d) || m < 1 || m > 12 || d < 1 || d > 31) return false;
        *out = almanac::day_of(m, d);
        const almanac::Date back = almanac::date(*out);
        return back.month == m && back.day == d;
    }
    static bool span(const std::string& w, std::string* a, std::string* b) {
        const size_t at = w.find("..");
        *a = w.substr(0, at);
        *b = at == std::string::npos ? *a : w.substr(at + 2);
        return !a->empty() && !b->empty();
    }
    // "a | b | c", each trimmed.
    static std::vector<std::string> parts(const std::string& v) {
        std::vector<std::string> out;
        for (size_t i = 0;;) {
            const size_t j = v.find('|', i);
            out.push_back(trim(v.substr(i, j == std::string::npos ? j : j - i)));
            if (j == std::string::npos) return out;
            i = j + 1;
        }
    }
    void occasion(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Occasion& o = s.occasions[idx];
        if (k == "title") { o.title = widen(v); return; }
        if (lang) { problem("a language file changes only an occasion's title"); return; }
        if (k == "cast") {
            Cast c;
            bool ok = w.size() == 1 || (w.size() >= 4 && w.size() <= 6);
            if (ok) c.npc = lower(w[0]);
            if (ok && w.size() >= 4) {
                ok = number(w[1], &c.x) && number(w[2], &c.z) && number(w[3], &c.yaw) && std::fabs(c.x) < 2048 && std::fabs(c.z) < 2048 && std::fabs(c.yaw) <= 360;
                c.placed = true;
            }
            if (ok && w.size() >= 5) { c.act = lower(w[4]); if (!act_word(c.act)) problem("cast: nobody can '%s'", c.act.c_str()); }
            if (ok && w.size() == 6) { ok = integer(w[5], &c.y); c.has_y = true; }
            if (!ok || o.cast.size() >= 16) problem("cast: <npc> [x z yaw [what he does [height]]], sixteen at most");
            else o.cast.push_back(c);
        } else if (k == "days") {
            for (const auto& d : w) {
                const int bit = day_named(lower(d));
                if (!bit) problem("days: mon tue wed thu fri sat sun weekdays weekend holiday, not '%s'", d.c_str());
                o.days |= unsigned(bit);
            }
        } else if (k == "dates") {
            for (const auto& d : w) {
                std::string a, b;
                Occasion::Span q{};
                if (!span(d, &a, &b) || !date_named(a, &q.first) || !date_named(b, &q.last)) problem("dates: MM-DD or MM-DD..MM-DD, not '%s'", d.c_str());
                else o.dates.push_back(q);
            }
        } else if (k == "hours") {
            for (const auto& d : w) {
                std::string a, b;
                Occasion::Hours q{};
                if (!span(d, &a, &b) || !number(a, &q.from) || !number(b, &q.to) || q.from < 0 || q.from >= 24 || q.to <= q.from || q.to > q.from + 24) problem("hours: 9..17.5 or 21..26, not '%s'", d.c_str());
                else o.hours.push_back(q);
            }
        } else if (k == "when") conds(v, &o.when);
        else if (k == "also") conds(v, &o.also);
        else if (k == "chance") {
            if (!integer(v, &o.chance) || o.chance < 1 || o.chance > 100) problem("chance: 1 to 100 of a hundred days");
        } else problem("[occasion]: unknown key '%s'", k.c_str());
    }
    void chat(const std::string& k, const std::string& v) {
        Chat& c = s.chats[idx];
        std::vector<std::string> p = parts(v);
        const bool row = k == "ask" || k == "scene";
        auto& list = k == "hello" ? c.hello : row ? c.rows : c.bye;
        if (k != "hello" && k != "bye" && !row) { problem("[chat]: unknown key '%s'", k.c_str()); return; }
        if (lang) {                                     // the words only, in the main file's order
            int& at = k == "hello" ? lang_hello : row ? lang_row : lang_bye;
            const bool two = k == "ask";
            if (at >= int(list.size()) || p.size() != (two ? 2u : 1u) || (row && two != list[at].talk.empty())) {
                problem("[chat %s]: %s: a line the main file does not have there", c.npc.c_str(), k.c_str());
                return;
            }
            ChatLine& l = list[at++];
            (row ? l.ask : l.answer) = text_of(p[0]);
            if (two) l.answer = text_of(p[1]);
            return;
        }
        ChatLine l;
        const size_t words_ = row ? 2 : 1;              // before them, if there is one part more, what must hold
        if (p.size() == words_ + 1) {
            if (!conds(p[0], &l.when)) return;
            p.erase(p.begin());
        }
        if (p.size() != words_) { problem("%s = %s", k.c_str(), k == "ask" ? "[conditions |] question | answer" : k == "scene" ? "[conditions |] talk | what she says" : "[conditions |] line"); return; }
        for (const auto& q : p) if (q.empty()) { problem("%s: an empty part", k.c_str()); return; }
        if (k == "scene") { l.talk = lower(p[0]); l.ask = text_of(p[1]); l.ask_words = p[1]; }
        else if (k == "ask") { l.ask = text_of(p[0]); l.answer = text_of(p[1]); l.ask_words = p[0]; l.answer_words = p[1]; }
        else { l.answer = text_of(p[0]); l.answer_words = p[0]; }
        if (l.ask.size() > 78 || l.answer.size() > 250) problem("[chat %s]: longer than the panel holds (78 and 250)", c.npc.c_str());
        list.push_back(l);
    }
    void errand(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Errand& e = s.errands[idx];
        if (k == "title") e.title = widen(v);
        else if (lang) problem("a language file changes only an errand's title");
        else if (k == "npc" && w.size() == 1) e.npc = lower(w[0]);
        else if (k == "steps") for (const auto& t : w) {
            const size_t cut = t.find('/');
            e.steps.push_back(cut == t.size() - 1 ? std::string() : lower(t.substr(0, cut)));
            e.other.push_back(cut == std::string::npos ? std::string() : lower(t.substr(cut + 1)));
        }
        else if (k == "secret") { if (!yes(w.empty() ? "" : w[0], &e.secret)) problem("secret: yes or no"); }
        else problem("[errand]: npc, title, steps and secret, not '%s'", k.c_str());
    }
    void walk(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Walk& q = s.walks[idx];
        if (k == "npc" && w.size() == 1) q.npc = lower(w[0]);
        else if (k == "over" && w.size() == 1) q.over = lower(w[0]);
        else if (k == "when") conds(v, &q.when);
        else if (k == "waits" && w.size() == 1 && number(w[0], &q.waits) && (q.waits == 0 || (q.waits >= 2 && q.waits <= 60))) return;
        else if (k == "pace" && (w.size() == 1 || w.size() == 2) && lower(w[0]) == "hurry") {
            q.hurry = true;
            q.hurry_when = w.size() == 2 ? lower(w[1]) : "";
        } else if (k == "pause" && (w.size() == 2 || (w.size() == 3 && lower(w[2]) == "glass")) &&
                   number(w[0], &q.pause) && q.pause > 0 && q.pause <= 300 && number(w[1], &q.facing) && std::fabs(q.facing) <= 360) {
            q.glass = w.size() == 3;
        } else if (k == "way" && !w.empty() && w.size() % 2 == 0) {
            for (const auto& a : w) {
                double d;
                if (!number(a, &d) || std::fabs(d) > 2048) { problem("way: x z x z .. in blocks"); return; }
                q.way.push_back(d);
            }
        } else problem("[walk]: npc, when, way, over, waits, pace = hurry [flag], pause = seconds facing [glass]; not '%s'", k.c_str());
    }
    void watch(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Strain& q = s.watches[idx];
        if (k == "title") q.title = widen(v);
        else if (lang) problem("a language file changes only a watch's title");
        else if (k == "over" && w.size() == 1) q.over = lower(w[0]);
        else if (k == "when") conds(v, &q.when);
        else if (k == "seconds" && w.size() == 1 && number(w[0], &q.seconds) && q.seconds > 0 && q.seconds <= 3600) return;
        else if (k == "knocks" && w.size() == 1 && integer(w[0], &q.knocks) && q.knocks > 0 && q.knocks < 100) return;
        else if (k == "seen_by" && (w.size() == 2 || (w.size() == 3 && lower(w[2]) == "lit")) &&
                 number(w[1], &q.metres) && q.metres > 0 && q.metres <= 60) {
            q.seer = lower(w[0]);
            q.lit = w.size() == 3;
        } else if ((k == "windows" || k == "shade") && !w.empty()) {
            for (const auto& z : w) (k == "windows" ? q.windows : q.shade).push_back(lower(z));
        } else problem("[watch]: title, when, over, seconds, knocks, seen_by = npc metres [lit], windows, shade; not '%s'", k.c_str());
    }
    bool colour(const std::string& w, uint32_t* out) {
        if (w.size() != 6 || w.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
        *out = uint32_t(std::strtoul(w.c_str(), nullptr, 16));
        return true;
    }
    void wheels(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Wheels& c = s.cars[idx];
        if (k == "name") c.name = widen(v);
        else if (lang) problem("a language file changes only a car's name");
        else if (k == "kind" && w.size() == 1) c.kind = lower(w[0]);
        else if (k == "at" && w.size() == 3 && number(w[0], &c.x) && number(w[1], &c.z) && number(w[2], &c.yaw)) return;
        else if (k == "tint" && w.size() == 1 && colour(w[0], &c.tint)) return;
        else if (k == "stalled") { if (!yes(v, &c.stalled)) problem("stalled: yes or no"); }
        else if (k == "when") conds(v, &c.when);
        else problem("[car]: kind, at = x z yaw, tint = rrggbb, stalled = yes, when, name; not '%s'", k.c_str());
    }
    void prop(const std::string& k, const std::string& v, const std::vector<std::string>& w) {
        Prop& c = s.props[idx];
        if (k == "model" && w.size() == 1) c.model = lower(w[0]);
        else if (k == "at" && (w.size() == 3 || w.size() == 4) && number(w[0], &c.x) && number(w[1], &c.z) && number(w[2], &c.yaw) && (w.size() == 3 || integer(w[3], &c.y))) c.has_y = w.size() == 4;
        else if (k == "scale" && w.size() == 1 && number(w[0], &c.scale) && c.scale > 0 && c.scale <= 20) return;
        else if (k == "tint" && w.size() == 1 && colour(w[0], &c.tint)) return;
        else if (k == "when") conds(v, &c.when);
        else if (k == "light" && (w.size() == 2 || (w.size() == 3 && number(w[2], &c.lift) && c.lift >= 0 && c.lift <= 4000)) && number(w[0], &c.light) && number(w[1], &c.power) && c.light > 0 && c.light <= 12 && c.power > 0 && c.power <= 3) return;
        else problem("[prop]: model, at = x z yaw [height], scale, tint = rrggbb, light = metres power [height], when; not '%s'", k.c_str());
    }
    void stage(const std::string& k, const std::vector<std::string>& w) {
        StageSet& t = s.stages[idx];
        std::vector<double> d(w.size());
        bool ok = w.size() <= 32;
        for (size_t i = 0; ok && i < w.size(); ++i) ok = number(w[i], &d[i]);
        if (k == "seat" && ok && w.size() == 3) { t.x = d[0]; t.z = d[1]; t.yaw = d[2]; }
        else if (k == "house" && ok && w.size() >= 6 && w.size() % 2 == 0) t.house = d;
        else if (k == "keeper" && ok && w.size() == 2) { t.kx = d[0]; t.kz = d[1]; }
        else if ((k == "floor" || k == "room") && ok && w.size() == 1) (k == "floor" ? t.floor : t.room) = int(d[0]);
        else problem("[stage]: seat x z yaw, floor y, room n, house x z x z .. (its corners, blocks), keeper x z; the rest in units");
    }

    // gesture = <name> <animation>
    void gesture(const std::vector<std::string>& w, std::vector<Gesture>* out) {
        Gesture g;
        int n;
        if (w.size() != 2 || integer(w[0], &n) || !integer(w[1], &g.anim) || g.anim < 0 || g.anim > 2000) {
            problem("gesture = <name> <animation>");
            return;
        }
        g.name = lower(w[0]);
        if (gesture_anim(*out, g.name) >= 0) problem("gesture %s again", g.name.c_str());
        out->push_back(g);
    }

    void section(const std::string& head) {
        const std::vector<std::string> w = words(lower(head));
        sec = kSkip;
        idx = -1;
        lang_said = false;
        lang_note = 0;
        lang_hello = lang_row = lang_bye = 0;
        lang_moves.clear();
        if (w.empty()) {
            problem("an empty [section]");
            return;
        }
        const std::string& type = w[0];
        const std::string id = w.size() > 1 ? w[1] : std::string();
        if (w.size() > 2) problem("[%s]: one id, no spaces in it", head.c_str());
        if (type == "quest") {
            sec = kQuest;
            return;
        }
        if (type == "strings") {
            if (!lang) problem("[strings] belongs in a language file");
            sec = kStrings;
            return;
        }
        if (type == "lara" && id.empty()) {
            if (lang) problem("[lara] belongs in the main file");
            else sec = kLara;
            return;
        }
        if (id.empty()) {
            problem("[%s] needs an id: [%s name]", type.c_str(), type.c_str());
            return;
        }
        if (type == "npc") {
            sec = kNpc;
            idx = s.npc_index(id);
            if (lang) {
                if (idx < 0) problem("[npc %s] is not in the main file", id.c_str());
                return;
            }
            if (idx >= 0) problem("[npc %s] again (first in %s)", id.c_str(), s.npcs[idx].file.c_str());
            Npc n;
            n.id = id;
            n.file = file;
            n.level = level;
            n.name = widen(id);
            if (!n.name.empty()) n.name[0] = static_cast<wchar_t>(towupper(n.name[0]));
            s.npcs.push_back(n);
            idx = static_cast<int>(s.npcs.size()) - 1;
        } else if (type == "zone") {
            sec = kZone;
            if (lang) { sec = kSkip; return; }
            if (s.zone_index(id) >= 0) problem("[zone %s] again", id.c_str());
            Zone z;
            z.id = id;
            z.file = file;
            z.level = level;
            s.zones.push_back(z);
            idx = static_cast<int>(s.zones.size()) - 1;
        } else if (type == "barrier") {
            sec = kBarrier;
            if (lang) { sec = kSkip; return; }
            Barrier b;
            b.id = id;
            b.file = file;
            b.level = level;
            s.barriers.push_back(b);
            idx = static_cast<int>(s.barriers.size()) - 1;
        } else if (type == "item") {
            sec = kItem;
            if (lang) { sec = kSkip; return; }
            if (s.item_index(id) >= 0) problem("[item %s] again", id.c_str());
            Item it;
            it.id = id;
            it.file = file;
            it.level = level;
            s.items.push_back(it);
            idx = static_cast<int>(s.items.size()) - 1;
        } else if (type == "memory") {
            phase=-1;
            if(!identifier(id,39)){problem("invalid memory id %s",id.c_str());return;}
            for(size_t i=0;i<s.topics.size();++i)if(s.topics[i].id==id)idx=int(i);
            if(lang){
                if(idx<0)problem("[memory %s] is not in the main file",id.c_str());
                else sec=kMemory;
                return;
            }
            if(idx>=0){problem("duplicate memory %s",id.c_str());return;}
            idx=int(s.topics.size());
            s.topics.emplace_back();
            auto& m=s.topics.back();
            m.id=id;m.file=file;m.level=level;sec=kMemory;
        } else if (type == "errand") {
            for (size_t i = 0; i < s.errands.size(); ++i) if (s.errands[i].id == id) idx = int(i);
            if (lang ? idx < 0 : idx >= 0) { problem(lang ? "[errand %s] is not in the main file" : "[errand %s] again", id.c_str()); return; }
            if (!lang) {
                Errand e;
                e.id = id; e.file = file; e.level = level;
                s.errands.push_back(e);
                idx = int(s.errands.size()) - 1;
            }
            sec = kErrand;
        } else if (type == "walk" || type == "watch" || type == "car" || type == "prop") {
            auto open = [&](auto& list, Sec one, bool words_) {
                for (size_t i = 0; i < list.size(); ++i) if (list[i].id == id) idx = int(i);
                if (lang && !words_) return;
                if (lang ? idx < 0 : idx >= 0) { problem(lang ? "[%s %s] is not in the main file" : "[%s %s] again", type.c_str(), id.c_str()); return; }
                if (!lang) {
                    list.emplace_back();
                    list.back().id = id; list.back().file = file; list.back().level = level;
                    idx = int(list.size()) - 1;
                }
                sec = one;
            };
            if (type == "walk") open(s.walks, kWalk, false);
            else if (type == "watch") open(s.watches, kWatch, true);
            else if (type == "car") open(s.cars, kCar, true);
            else open(s.props, kProp, false);
        } else if (type == "occasion" || type == "chat" || type == "stage") {
            const bool party = type == "occasion", words_ = type == "chat";
            idx = party ? s.occasion_index(id) : words_ ? s.chat_index(id) : -1;
            for (size_t i = 0; !party && !words_ && i < s.stages.size(); ++i) if (s.stages[i].id == id) idx = int(i);
            if (lang) {
                if (idx < 0) problem("[%s %s] is not in the main file", type.c_str(), id.c_str());
                else if (party || words_) sec = party ? kOccasion : kChat;
                return;
            }
            if (idx >= 0) { problem("[%s %s] again", type.c_str(), id.c_str()); return; }
            if (party) {
                Occasion o;
                o.id = id; o.file = file; o.level = level;
                s.occasions.push_back(o);
                idx = int(s.occasions.size()) - 1; sec = kOccasion;
            } else if (words_) {
                Chat c;
                c.npc = id; c.file = file;
                s.chats.push_back(c);
                idx = int(s.chats.size()) - 1; sec = kChat;
            } else {
                StageSet t;
                t.id = id; t.file = file; t.level = level;
                s.stages.push_back(t);
                idx = int(s.stages.size()) - 1; sec = kStage;
            }
        } else if (type == "talk") {
            sec = kTalk;
            idx = s.talk_index(id);
            if (lang) {
                if (idx < 0) problem("[talk %s] is not in the main file", id.c_str());
                return;
            }
            if (idx >= 0) problem("[talk %s] again (first in %s)", id.c_str(), s.talks[idx].file.c_str());
            Talk t;
            t.id = id;
            t.file = file;
            t.level = level;
            s.talks.push_back(t);
            idx = static_cast<int>(s.talks.size()) - 1;
        } else {
            problem("unknown section [%s] (quest, lara, npc, zone, barrier, item, memory, talk, occasion, chat, errand, stage, walk, watch, car, prop%s)", type.c_str(), lang ? ", strings" : "");
        }
    }

    void key(const std::string& k, const std::string& raw) {
        const std::string v = (k == "detail" || k == "aside" || k == "say" || k == "do" || k == "name" || k == "title" || k == "prompt" ||
                               (sec == kChat) ||
                               k == "font" || k == "lara") ? raw : uncomment(raw);
        const std::vector<std::string> w = words(v);
        double d;
        switch (sec) {
            case kNone:
                problem("'%s' before any [section]", k.c_str());
                return;
            case kSkip:
                return;
            case kQuest:
                if (k == "level") {
                    if (!integer(v, &level) || level < -1) problem("level: a level number (0 = Lara's Home)");
                } else if (k != "title" && k != "id") {
                    problem("[quest]: unknown key '%s'", k.c_str());
                }
                return;
            case kStrings:
                if (k == "font") s.font = widen(v);
                else if (k == "lara") s.lara_name = widen(v);
                else if (k == "talk") {
                    if (v.find("{name}") == std::string::npos) problem("talk: {name} must be in it");
                    else s.ui_talk = widen(v);
                }
                else if (k == "examine") s.ui_examine = widen(v);
                else if (k == "ride") s.ui_ride = widen(v);
                else if (k == "get_off") s.ui_get_off = widen(v);
                else if (k == "next") s.ui_next = widen(v);
                else if (k == "close") s.ui_close = widen(v);
                else if (k == "quest") s.ui_quest = widen(v);
                else problem("[strings]: unknown key '%s'", k.c_str());
                return;
            case kOccasion: if (idx >= 0) occasion(k, v, w); return;
            case kChat: if (idx >= 0) chat(k, v); return;
            case kErrand: if (idx >= 0) errand(k, v, w); return;
            case kStage: if (idx >= 0) stage(k, w); return;
            case kWalk: if (idx >= 0) walk(k, v, w); return;
            case kWatch: if (idx >= 0) watch(k, v, w); return;
            case kCar: if (idx >= 0) wheels(k, v, w); return;
            case kProp: if (idx >= 0) prop(k, v, w); return;
            case kLara:
                if (k == "gesture") gesture(w, &s.lara_gestures);
                else problem("[lara]: unknown key '%s'", k.c_str());
                return;
            case kNpc: {
                if (idx < 0) return;
                Npc& n = s.npcs[idx];
                if (k == "name") { n.name = widen(v); return; }
                if (lang) { problem("a language file changes only an NPC's name"); return; }
                if (k == "voice") {
                    if (w.size() != 1) problem("voice: a sound id");
                    else n.voice = lower(w[0]);
                    return;
                }
                if (k == "gesture") { gesture(w, &n.gestures); return; }
                if (k == "citizen") {               // yes: only a name over his lines; a name: that one of the town's book
                    if (!yes(v, &n.citizen)) n.called = v;
                    return;
                }
                if (k == "looks") {
                    if (w.size() != 2 || !integer(w[1], &n.seed) || n.seed < 0) problem("looks = <kind of the crowd> <number>");
                    else n.looks = lower(w[0]);
                    return;
                }
                if (k == "bears") { if (manner_word(n.bears = lower(v)) < 0) problem("bears: plain brisk tired low cross merry nervous drunk limping strolling old, not '%s'", v.c_str()); return; }
                if (k == "follows") {
                    if (w.empty() || w.size() > 2 || (w.size() == 2 && (!number(w[1], &n.gap) || n.gap < 1 || n.gap > 20))) problem("follows = <flag> [metres behind her]");
                    else n.follows = lower(w[0]);
                    return;
                }
                if (k == "vanishes") { if (!yes(v, &n.vanishes)) problem("vanishes: yes or no"); return; }
                if (k == "greet") {
                    if (w.empty() || w.size() > 2 ||
                        (w.size() == 2 && (!number(w[1], &n.greet_at) || n.greet_at <= 0 || n.greet_at > 30)))
                        problem("greet = <gesture> [blocks]");
                    else n.greet = lower(w[0]);
                    return;
                }
                if (k == "route") {
                    Waypoint p;
                    if (w.size() < 2 || w.size() > 4 || !number(w[0], &p.x) || !number(w[1], &p.z) ||
                        std::fabs(p.x) > 100000 || std::fabs(p.z) > 100000 ||
                        (w.size() >= 3 && (!number(w[2], &p.wait) || p.wait < 0 || p.wait > 3600)) ||
                        (w.size() == 4 && (!number(w[3], &p.deg) || std::fabs(p.deg) > 360))) {
                        problem("route: x z (blocks) [wait seconds 0..3600] [facing degrees -360..360]");
                        return;
                    }
                    if (n.route.size() >= 256) { problem("route: at most 256 way points"); return; }
                    p.has_deg = w.size() == 4;
                    n.route.push_back(p);
                    return;
                }
                if (k == "route_mode") {
                    const std::string mode = lower(v);
                    if (mode != "loop" && mode != "back") problem("route_mode: loop or back");
                    else n.route_back = mode == "back";
                    return;
                }
                if (k == "object") {
                    if (!integer(v, &n.object) || n.object < 0 || n.object > 300) problem("object: a TR1 object id");
                } else if (k == "near") {
                    if (w.size() != 2 || !number(w[0], &n.x) || !number(w[1], &n.z)) {
                        problem("near: x z in blocks");
                        return;
                    }
                    n.has_near = true;
                } else if (k == "angle") {
                    if (!number(v, &n.angle) || n.angle < -360 || n.angle > 360) {
                        problem("angle: degrees (0 = +z, 90 = +x)");
                        return;
                    }
                    n.has_angle = true;
                } else if (k == "mouth") {
                    int count=0,head=0;
                    double y=0,z=0,width=0;
                    if(w.size()!=5 || !integer(w[0],&count) || !integer(w[1],&head) ||
                       !number(w[2],&y) || !number(w[3],&z) || !number(w[4],&width) ||
                       count<3 || count%3 || count>2000000 || head<0 || head>=32 ||
                       std::abs(y)>2000 || std::abs(z)>1000 || width<4 || width>80)
                        problem("mouth: expected index count, head joint, lip Y, Z and half width");
                    else n.mouth={count,head,float(y),float(z),float(width)};
                } else if (k == "eye") {
                    if (!integer(v, &n.eye) || n.eye < 100 || n.eye > 3000) problem("eye: units above its feet");
                } else if (k == "look" || k == "reach" || k == "solid") {
                    if (!number(v, &d) || d < 0 || d > 30) { problem("%s: blocks", k.c_str()); return; }
                    (k == "look" ? n.look : k == "reach" ? n.reach : n.solid) = d;
                } else if (k == "idle") {
                    if (!integer(v, &n.anim_idle) || n.anim_idle < -1) problem("idle: an animation of the object");
                } else if (k == "walk") {
                    int a[3];
                    bool ok = w.size() == 1 || w.size() == 3;
                    for (size_t i = 0; ok && i < w.size(); ++i) ok = integer(w[i], &a[i]) && a[i] >= 0;
                    if (!ok) { problem("walk: the walk loop, or start, loop and stop animations"); return; }
                    if (w.size() == 1) n.anim_walk = a[0];
                    else { n.anim_walk_start = a[0]; n.anim_walk = a[1]; n.anim_walk_stop = a[2]; }
                } else if (k == "walk_speed") {
                    if (!integer(v, &n.walk_speed) || n.walk_speed < 1 || n.walk_speed > 200) problem("walk_speed: units a tick");
                } else if (k == "shoulder") {
                    const std::string l = lower(v);
                    if (l == "right") n.shoulder = 1;
                    else if (l == "left") n.shoulder = -1;
                    else problem("shoulder: left or right");
                } else {
                    problem("[npc]: unknown key '%s'", k.c_str());
                }
                return;
            }
            case kZone: {
                Zone& z = s.zones[idx];
                if (k == "area") {
                    double a[4];
                    bool ok = w.size() == 4;
                    for (size_t i = 0; ok && i < 4; ++i) ok = number(w[i], &a[i]);
                    if (!ok) { problem("area: x0 z0 x1 z1 in blocks"); return; }
                    z.x0 = std::min(a[0], a[2]); z.x1 = std::max(a[0], a[2]);
                    z.z0 = std::min(a[1], a[3]); z.z1 = std::max(a[1], a[3]);
                } else if (k == "height") {
                    int a[2];
                    if (w.size() != 2 || !integer(w[0], &a[0]) || !integer(w[1], &a[1])) {
                        problem("height: y0 y1 in units (engine y grows downward)");
                        return;
                    }
                    z.y0 = std::min(a[0], a[1]);
                    z.y1 = std::max(a[0], a[1]);
                } else if (k == "pin") {
                    if (!integer(v, &z.pin)) problem("pin: a height in units");
                } else {
                    problem("[zone]: unknown key '%s'", k.c_str());
                }
                return;
            }
            case kBarrier: {
                Barrier& b = s.barriers[idx];
                if (k == "cells") {
                    int a[4];
                    bool ok = w.size() == 4;
                    for (size_t i = 0; ok && i < 4; ++i) ok = integer(w[i], &a[i]) && a[i] >= 0;
                    if (!ok) { problem("cells: x0 z0 x1 z1, whole cells"); return; }
                    b.cx0 = std::min(a[0], a[2]); b.cx1 = std::max(a[0], a[2]);
                    b.cz0 = std::min(a[1], a[3]); b.cz1 = std::max(a[1], a[3]);
                    if ((b.cx1 - b.cx0 + 1) * (b.cz1 - b.cz0 + 1) > 64) problem("cells: at most 64 cells");
                } else if (k == "room") {
                    if (!integer(v, &b.room) || b.room < 0) problem("room: a room number");
                } else if (k == "open_when") {
                    conds(v, &b.open_when);
                } else {
                    problem("[barrier]: unknown key '%s'", k.c_str());
                }
                return;
            }
            case kItem: {
                Item& it = s.items[idx];
                if (k == "object") {
                    if (!integer(v, &it.object) || it.object < 0 || it.object > 300) problem("object: a TR1 object id");
                } else if (k == "near") {
                    if (w.size() != 2 || !number(w[0], &it.x) || !number(w[1], &it.z)) {
                        problem("near: x z in blocks");
                        return;
                    }
                    it.has_near = true;
                } else if (k == "pickup") {
                    if (!yes(v, &it.pickup)) problem("pickup: yes or no");
                } else {
                    problem("[item]: unknown key '%s'", k.c_str());
                }
                return;
            }
            case kMemory: {
                auto& m=s.topics[idx];
                auto invalid=[&](){
                    problem("[memory %s]: invalid %s",m.id.c_str(),k.c_str());
                    if(!lang)m.valid=false;
                };
                if(k=="phase"){
                    phase=-1;
                    if(!identifier(v,23)){invalid();return;}
                    for(size_t i=0;i<m.phases.size();++i)
                        if(m.phases[i].id==v)phase=int(i);
                    if(lang){if(phase<0)invalid();return;}
                    if(phase>=0 || m.phases.size()>=32){invalid();return;}
                    phase=int(m.phases.size());
                    m.phases.emplace_back();
                    m.phases.back().id=v;
                }else if(k=="match"){
                    auto text=widen(v);
                    if(text.empty() || text.size()>135 || text.front()==L'|' || text.back()==L'|' ||
                       text.find(L"||")!=std::wstring::npos){invalid();return;}
                    m.cue=text;
                }else if(k=="say" || k=="detail" || k=="aside"){
                    auto text=widen(v);
                    if(phase<0 || text.empty() || text.size()>92 || text.find_first_of(L"\t\r\n")!=std::wstring::npos){
                        invalid();return;
                    }
                    m.phases[phase].line[k=="say"?0:k=="detail"?1:2]=text;
                }else if(lang)invalid();
                else if(k=="npc" && identifier(v,47))m.npc=v;
                else if(k=="type" && (v=="collect" || v=="prepare" || v=="meeting" || v=="task"))m.type=v;
                else if(k=="when" && phase>=0){
                    auto& values=m.phases[phase].when;
                    size_t n=s.problems.size();
                    if(!conds(v,&values) || s.problems.size()!=n || values.empty())invalid();
                }else invalid();
                return;
            }
            case kTalk: {
                if (idx < 0) return;
                Talk& t = s.talks[idx];
                if (k == "say") {
                    const size_t c = v.find(':');
                    if (c == std::string::npos) { problem("say = <who>: <text> (who: lara, an NPC, or - )"); return; }
                    Line l;
                    l.speaker = lower(trim(v.substr(0, c)));
                    const size_t p = l.speaker.find('(');     // <who> (<gesture>): <text>
                    if (p != std::string::npos) {
                        if (l.speaker.back() != ')') { problem("say = <who> (<gesture>): <text>"); return; }
                        l.gesture = trim(l.speaker.substr(p + 1, l.speaker.size() - p - 2));
                        l.speaker = trim(l.speaker.substr(0, p));
                    }
                    if (l.speaker == "-") l.speaker.clear();
                    l.text = text_of(trim(v.substr(c + 1)));
                    if (!lang) l.words = trim(v.substr(c + 1));
                    if (lang && !lang_said) {
                        lang_words.clear();
                        for (const Line& o : t.lines) { lang_moves.push_back(o.gesture); lang_words.push_back(o.words); }
                        t.lines.clear();
                        lang_said = true;
                    }
                    if (lang && l.gesture.empty() && t.lines.size() < lang_moves.size()) l.gesture = lang_moves[t.lines.size()];
                    if (lang && t.lines.size() < lang_words.size()) l.words = lang_words[t.lines.size()];
                    t.lines.push_back(l);
                    return;
                }
                if (k == "prompt") { t.prompt = widen(v); return; }
                if (lang) {
                    if (k == "do" && lower(w.empty() ? "" : w[0]) == "note") {
                        Action a;
                        if (!action(v, &a)) return;
                        int seen = 0;
                        for (Action& x : t.actions)
                            if (x.kind == Action::kNote && seen++ == lang_note) {
                                x.text = a.text;
                                break;
                            }
                        ++lang_note;
                    } else {
                        problem("a language file changes only say, prompt and note text");
                    }
                    return;
                }
                if (k == "on") {
                    const std::string t0 = w.empty() ? "" : lower(w[0]);
                    if (t0 == "auto" && w.size() == 1) {
                        t.on = Trigger::kAuto;
                    } else if ((t0 == "hear" || t0 == "call") && w.size() == 2) {
                        t.on = t0 == "hear" ? Trigger::kHear : Trigger::kCall;
                        t.target = lower(w[1]);
                        if (t.on == Trigger::kHear) t.captions = true;
                    } else if ((t0 == "enter" || t0 == "use" || t0 == "talk") && w.size() == 2) {
                        t.on = t0 == "enter" ? Trigger::kEnter : t0 == "use" ? Trigger::kUse : Trigger::kTalk;
                        t.target = lower(w[1]);
                        if (t.on == Trigger::kTalk && t.npc.empty()) t.npc = t.target;
                    } else {
                        problem("on: enter <zone>, use <zone>, talk <npc>, hear <npc>, call home or auto");
                    }
                } else if (k == "npc") {
                    t.npc = lower(v);
                } else if (k == "when") {
                    conds(v, &t.when);
                } else if (k == "once") {
                    if (!yes(v, &t.once)) problem("once: yes or no");
                } else if (k == "rings") {
                    if (w.size() == 1) t.rings = lower(w[0]); else problem("rings: one NPC, who is rung up in this talk");
                } else if (k == "ear") {
                    if (w.size() != 1 || !number(w[0], &t.ear) || t.ear < 2 || t.ear > 20) problem("ear: metres, 2 to 20, from which she hears two who talk");
                } else if (k == "captions") {
                    if (!yes(v, &t.captions)) problem("captions: yes or no");
                } else if (k == "at_once") {
                    if (!yes(v, &t.at_once)) problem("at_once: yes or no");
                } else if (k == "where") {
                    t.mark = lower(v);
                } else if (k == "camera") {
                    const std::string l = lower(v);
                    if (l == "auto") t.camera = Shot::kAuto;
                    else if (l == "over_npc") t.camera = Shot::kOverNpc;
                    else if (l == "over_lara") t.camera = Shot::kOverLara;
                    else if (l == "none") t.camera = Shot::kNone;
                    else if (l == "portrait") t.camera = Shot::kPortrait;
                    else if (l.compare(0, 5, "view ") == 0) {
                        // view <x> <y> <z> look <x> <y> <z>: x and z in blocks, y in units (y down, as heights)
                        const std::vector<std::string> vw = words(l);
                        double n[6];
                        bool ok = vw.size() == 8 && vw[4] == "look";
                        for (int i = 0; ok && i < 6; ++i) ok = number(vw[i < 3 ? 1 + i : 2 + i], &n[i]);
                        if (ok) {
                            t.camera = Shot::kView;
                            t.view[0] = n[0] * 1024.0; t.view[1] = n[1]; t.view[2] = n[2] * 1024.0;
                            t.look[0] = n[3] * 1024.0; t.look[1] = n[4]; t.look[2] = n[5] * 1024.0;
                        } else {
                            problem("camera: view <x> <y> <z> look <x> <y> <z> (x, z blocks; y units), not '%s' (%zu words)", l.c_str(), w.size());
                        }
                    }
                    else problem("camera: auto, over_npc, over_lara, none, portrait or view ... look ...");
                } else if (k == "performance") {
                    if(!t.performance.empty() || !identifier(v,32))problem("performance: expected one motion prefix");
                    else t.performance=v;
                } else if (k == "beat" || k == "reaction") {
                    auto& keys = k=="beat" ? t.beats : t.reactions;
                    acting::Beat b;
                    bool ok = w.size()==3 && integer(w[0], &b.line) && b.line>0 &&
                              integer(w[1], &b.at) && b.at>=0 && b.at<=3600000 &&
                              acting::direction(w[2].c_str(), b.pose);
                    if (ok) {
                        --b.line;
                        if (!keys.empty()) {
                            const auto& prev=keys.back();
                            ok=b.line>prev.line || (b.line==prev.line && b.at>prev.at);
                        }
                    }
                    if (ok && keys.size()<256) keys.push_back(b);
                    else problem("%s: expected ordered line, time in ms and a known expression",k.c_str());
                } else if (k == "cue") {
                    StageCue c;
                    if(w.size()!=6 || !integer(w[0],&c.slate) || c.slate<1 || c.slate>9999 ||
                       !integer(w[1],&c.duration) || c.duration<100 || c.duration>120000 ||
                       !integer(w[2],&c.reveal) || c.reveal< -1 || c.reveal>=c.duration ||
                       !identifier(w[3],32) || !identifier(w[4],32) ||
                       (w[5]!="-" && !identifier(w[5],63)) || t.cues.size()>=256)
                        problem("cue: expected shot, duration, caption time (-1 silent), body, glass and sound");
                    else {
                        c.body=w[3]; c.glass=w[4]; c.sound=w[5];
                        t.cues.push_back(c);
                    }
                } else if (k == "put") {        // put = x z y facing: this cue begins there
                    if (t.cues.empty() || t.cues.back().put || w.size() != 4 || !number(w[0], &t.cues.back().px) || !number(w[1], &t.cues.back().pz) ||
                        !integer(w[2], &t.cues.back().py) || !number(w[3], &t.cues.back().pyaw))
                        problem("put: after its cue, x and z in blocks, y in units, facing");
                    else t.cues.back().put = true;
                } else if (k == "push") {       // push = study|front: she opens it with her hands
                    const int which = w.size() == 1 ? w[0] == "study" ? 0 : w[0] == "front" ? 1 : -1 : -1;
                    if (t.cues.empty() || which < 0) problem("push: after its cue, study or front");
                    else t.cues.back().push = which;
                } else if (k == "door") {       // door = ms study|front open|shut
                    DoorMove m;
                    const int which = w.size() == 3 ? w[1] == "study" ? 0 : w[1] == "front" ? 1 : -1 : -1;
                    if (t.cues.empty() || which < 0 || !integer(w[0], &m.ms) || m.ms < 0 || m.ms > t.cues.back().duration || (w[2] != "open" && w[2] != "shut"))
                        problem("door: ms within its cue, study or front, open or shut");
                    else { m.which = which; m.open = w[2] == "open"; t.cues.back().doors.push_back(m); }
                } else if(k=="role"){
                    double a=0,b=0;
                    if(t.cues.empty() || !t.cues.back().role.empty() || w.size()!=3 ||
                       host_slot(w[0])<0 || !number(w[1],&a) || !number(w[2],&b) ||
                       !(0<=a && a<b && b<=1))
                        problem("role: expected clip and its start and end fractions");
                    else {
                        auto& cue=t.cues.back();
                        cue.role=w[0]; cue.from=a; cue.to=b;
                    }
                } else if (k=="mark" || k=="peer") {
                    Mark m;
                    if(t.cues.empty() || w.size()!=4 || !integer(w[0],&m.ms) || m.ms<0 ||
                       m.ms>t.cues.back().duration || !number(w[1],&m.x) || !number(w[2],&m.z) ||
                       !number(w[3],&m.yaw) || !(std::abs(m.x)<2048 && std::abs(m.z)<2048 && std::abs(m.yaw)<=720))
                        problem("mark: expected ms within cue, x z in blocks and yaw");
                    else {
                        auto& path=k=="mark"?t.cues.back().path:t.cues.back().partner;
                        if(path.size()>=64 || (path.empty()?m.ms!=0:m.ms<=path.back().ms))
                            problem("mark: start at zero and use increasing times");
                        else path.push_back(m);
                    }
                } else if (k == "cut") {
                    CameraCut c;
                    bool ok = (w.size() == 17 || (w.size() == 19 && w[17] == "lens" &&
                        number(w[18], &c.lens) && c.lens >= 1. && c.lens <= 5.)) && integer(w[0], &c.line) && c.line >= 1 &&
                        integer(w[1], &c.at) && c.at >= 0 && c.at <= 3600000 &&
                        integer(w[2], &c.duration) && c.duration > 0 && c.duration <= 3600000 &&
                        (w[3] == "world" || w[3] == "player" || w[3] == "partner" || w[3] == "pair") && w[10] == "to";
                    if (ok) {
                        --c.line;
                        c.local = w[3] != "world";
                        c.partner = w[3] == "partner";
                        c.pair = w[3] == "pair";
                        for (int i = 0; ok && i < 6; ++i) {
                            const double scale = !c.local && i % 3 != 1 ? 1024. : 1.;
                            ok = number(w[4+i], &c.from[i]) && number(w[11+i], &c.to[i]);
                            c.from[i] *= scale;
                            c.to[i] *= scale;
                            const double limit = c.local ? 32768. : 16000000.;
                            ok = ok && std::abs(c.from[i]) <= limit && std::abs(c.to[i]) <= limit;
                        }
                        if (!t.cuts.empty()) {
                            const auto& prev = t.cuts.back();
                            ok = ok && (c.line > prev.line || (c.line == prev.line && c.at > prev.at));
                        }
                    }
                    if (ok && t.cuts.size() < 128) t.cuts.push_back(c);
                    else problem("cut: expected ordered line, offset ms, duration ms, world/player/partner/pair, eye and look XYZ, to, eye and look XYZ, optional lens 1..5");
                } else if (k == "dub") {
                    if (!t.dub.empty() || w.empty()) problem("dub: expected one list of sound ids");
                    for (const auto& id : w) {
                        if (id != "-" && !identifier(id, 63)) problem("dub: invalid sound id");
                        t.dub.push_back(lower(id));
                    }
                } else if (k == "do") {
                    Action a;
                    if (action(v, &a)) t.actions.push_back(a);
                } else {
                    problem("[talk]: unknown key '%s'", k.c_str());
                }
                return;
            }
        }
    }

    void run(const std::string& text) {
        size_t i = 0;
        if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB &&
            static_cast<unsigned char>(text[2]) == 0xBF)
            i = 3;
        while (i < text.size()) {
            size_t j = text.find('\n', i);
            if (j == std::string::npos) j = text.size();
            ++line;
            const std::string l = trim(text.substr(i, j - i));
            i = j + 1;
            if (l.empty() || l[0] == ';' || l[0] == '#') continue;
            if (l[0] == '[') {
                const size_t e = l.find(']');
                if (e == std::string::npos) {
                    problem("a [section] without ]");
                    sec = kSkip;
                    continue;
                }
                section(trim(l.substr(1, e - 1)));
                continue;
            }
            const size_t eq = l.find('=');
            if (eq == std::string::npos) {
                problem("expected key = value");
                continue;
            }
            key(lower(trim(l.substr(0, eq))), trim(l.substr(eq + 1)));
        }
    }
};

struct ItemName { const char* name; int object; };
const ItemName kItems[] = {
    {"pistols", 0x54}, {"shotgun", 0x55}, {"magnums", 0x56}, {"uzis", 0x57},
    {"pistol_ammo", 0x58}, {"shotgun_ammo", 0x59}, {"magnum_ammo", 0x5A}, {"uzi_ammo", 0x5B},
    {"medipack", 0x5D}, {"big_medipack", 0x5E},
    {"puzzle1", 0x6E}, {"puzzle2", 0x6F}, {"puzzle3", 0x70}, {"puzzle4", 0x71},
    {"leadbar", 0x7E}, {"key1", 0x81}, {"key2", 0x82}, {"key3", 0x83}, {"key4", 0x84},
    {"pickup1", 0x8D}, {"pickup2", 0x8E}, {"scion", 0x8F},
};

std::string narrow(const std::wstring& w);
bool read_file(const std::wstring& path, std::string* out, Script& s) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    constexpr int limit = 4 << 20; // JOY net
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart < limit;
    if (ok) {
        out->resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        ok = size.QuadPart == 0 ||
             (ReadFile(h, &(*out)[0], static_cast<DWORD>(size.QuadPart), &got, nullptr) && got == size.QuadPart);
    }
    CloseHandle(h);
    if (!ok) s.problems.push_back(narrow(path) + ": cannot read " + std::to_string(size.QuadPart) +
                                  " bytes (limit " + std::to_string(limit) + " bytes)");
    return ok;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

}  // namespace

int Script::npc_index(const std::string& id) const {
    for (size_t i = 0; i < npcs.size(); ++i)
        if (npcs[i].id == id) return static_cast<int>(i);
    return -1;
}
int Script::zone_index(const std::string& id) const {
    for (size_t i = 0; i < zones.size(); ++i)
        if (zones[i].id == id) return static_cast<int>(i);
    return -1;
}
int Script::item_index(const std::string& id) const {
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].id == id) return static_cast<int>(i);
    return -1;
}
int Script::talk_index(const std::string& id) const {
    for (size_t i = 0; i < talks.size(); ++i)
        if (talks[i].id == id) return static_cast<int>(i);
    return -1;
}

int Script::chat_index(const std::string& npc) const {
    for (size_t i = 0; i < chats.size(); ++i)
        if (chats[i].npc == npc) return static_cast<int>(i);
    return -1;
}
int Script::car_index(const std::string& id) const {
    for (size_t i = 0; i < cars.size(); ++i)
        if (cars[i].id == id) return static_cast<int>(i);
    return -1;
}
int Script::occasion_index(const std::string& id) const {
    for (size_t i = 0; i < occasions.size(); ++i)
        if (occasions[i].id == id) return static_cast<int>(i);
    return -1;
}

// The chapters as city_fame.h numbers them.
int chapter_number(const std::string& name) {
    if (const int r = regions::find(name); r >= 0) return regions::k_regions[r].chapter;
    static const struct { const char* name; int chapter; } other[] = {{"home", 11}, {"mask", 12}, {"vegas", 13}, {"hallows", 19}, {"artifact", 20}};     // (no regions)
    for (const auto& o : other) if (name == o.name) return o.chapter;
    return -1;
}
bool clock_between(double hour, double from, double to) {
    return (hour >= from && hour < to) || (hour + 24 >= from && hour + 24 < to);
}
State state_of(const std::string& what) {
    State s;
    const auto w = words(lower(what));
    if (w.empty()) return s;
    static const struct { const char* name; State::What what; } one[] = {
        {"night", State::Night}, {"rain", State::Rain}, {"snow", State::Snow}, {"fog", State::Fog}, {"wet", State::Wet}, {"driving", State::Driving},
        {"still", State::Still}, {"lamps", State::Lamps}, {"swimming", State::Swimming}, {"radio", State::Radio}, {"riding", State::Riding}};
    State::What k = State::Unknown;
    for (const auto& o : one) if (w[0] == o.name) k = o.what;
    if (k != State::Unknown && (w.size() == 1 || (w.size() == 2 && (k == State::Driving || k == State::Radio)))) {
        s.what = k;
        if (w.size() == 2) s.who = w[1];
        if (k == State::Radio && w.size() == 2 && s.who != "kingsmere" && s.who != "undertow") s.what = State::Unknown;
        return s;
    }
    std::string a, b;
    if (w[0] == "hour" && w.size() == 2 && Parser::span(w[1], &a, &b) && number(a, &s.from) && number(b, &s.to) && s.from >= 0 && s.from < 24 && s.to > s.from && s.to <= s.from + 24) s.what = State::Hour;
    else if (w[0] == "date" && w.size() == 2 && Parser::span(w[1], &a, &b)) {
        int from = 0, to = 0;
        if (Parser::date_named(a, &from) && Parser::date_named(b, &to)) { s.what = State::Dates; s.from = from; s.to = to; }
    } else if (w[0] == "day" && w.size() >= 2) {
        s.what = State::Days;
        for (size_t i = 1; i < w.size(); ++i) {
            const int bit = Parser::day_named(w[i]);
            if (!bit) s.what = State::Unknown;
            s.days |= unsigned(bit);
        }
    } else if (w[0] == "near" && w.size() == 3 && number(w[2], &s.from) && s.from > 0) { s.what = State::Near; s.who = w[1]; }
    else if (w.size() == 2 && (w[0] == "room" || w[0] == "with" || w[0] == "told")) {
        s.what = w[0] == "room" ? State::Room : w[0] == "with" ? State::With : State::Told;
        s.who = w[1];
    }
    return s;
}
const ActWord* act_word(const std::string& name) {
    using namespace city;
    static const ActWord list[] = {
        // for a cast: what he is at while nobody speaks to him
        {"stand", ActTalkRelaxed, ActStand, MienPlain}, {"wait", ActTalkRelaxed, ActWait, MienPlain}, {"sit", ActSitTalk, ActSit, MienPlain}, {"chair", ActChairTalk, ActChair, MienPlain},
        {"lean", ActTalkRelaxed, ActLean, MienPlain}, {"rail", ActTalkRelaxed, ActRail, MienThought}, {"read", ActTalkRelaxed, ActRead, MienPlain}, {"sitread", ActSitTalk, ActSitRead, MienPlain},
        {"smoke", ActTalkRelaxed, ActSmoke, MienPlain}, {"phone", ActTalkRelaxed, ActPhone, MienPlain}, {"pace", ActTalkNervous, ActPace, MienThought}, {"work", ActTalkRelaxed, ActWork, MienPlain},
        {"eat", ActTalkRelaxed, ActEat, MienPlain}, {"papers", ActPapers, ActPapers, MienThought}, {"listen", ActTalkRelaxed, ActListen, MienThought}, {"lookup", ActTalkRelaxed, ActLookUp, MienThought},
        {"glass", ActTalkRelaxed, ActGlass, MienJoy}, {"dance", ActTalkExcited, ActDance, MienJoy}, {"kneel", ActKneel, ActKneel, MienThought}, {"grief", ActTalkSad, ActGrief, MienSorrow},
        // for a line: how he says it, and how he listens after it
        {"relaxed", ActTalkRelaxed, ActHearRelaxed, MienPlain}, {"sure", ActTalkSure, ActHearSure, MienPlain}, {"proud", ActTalkSure, ActHearSure, MienPride}, {"sad", ActTalkSad, ActHearSad, MienSorrow},
        {"angry", ActTalkAngry, ActHearAngry, MienAnger}, {"nervous", ActTalkNervous, ActHearNervous, MienFear}, {"excited", ActTalkExcited, ActHearExcited, MienJoy}, {"warm", ActTalkRelaxed, ActHearRelaxed, MienFondness},
        {"tired", ActTalkSad, ActHearRelaxed, MienTired}, {"awe", ActTalkRelaxed, ActFrozen, MienAwe}, {"yes", ActYes, ActHearRelaxed, MienPlain}, {"no", ActNo, ActHearRelaxed, MienPlain}, {"shrug", ActShrug, ActHearRelaxed, MienPlain},
        {"think", ActThink, ActThink, MienThought}, {"calm", ActCalm, ActHearRelaxed, MienPlain}, {"laugh", ActLaughLow, ActHearRelaxed, MienJoy}, {"laughs", ActLaughLoud, ActHearRelaxed, MienJoy}, {"cheer", ActCheer, ActHearExcited, MienJoy},
        {"clap", ActClap, ActHearExcited, MienJoy}, {"wave", ActWave, ActHearRelaxed, MienJoy}, {"point", ActPoint, ActHearRelaxed, MienPlain}, {"hand", ActHandOver, ActHearRelaxed, MienPlain}, {"note", ActNote, ActHearRelaxed, MienThought},
        {"photo", ActPhoto, ActHearRelaxed, MienJoy}, {"cough", ActCough, ActHearRelaxed, MienPain}, {"watch", ActWatch, ActHearNervous, MienThought}, {"round", ActLookRound, ActHearNervous, MienFear}, {"sorry", ActSorry, ActHearNervous, MienShame},
        {"breath", ActBreath, ActHearSad, MienSorrow}, {"nod", ActNod, ActHearRelaxed, MienPlain}, {"aghast", ActAghast, ActHearNervous, MienFear}, {"frozen", ActFrozen, ActFrozen, MienSurprise}, {"tears", ActGrief, ActHearSad, MienSorrow},
        {"sits", ActSitTalk, ActSit, MienPlain}};
    for (const auto& a : list) if (name == a.name) return &a;
    return nullptr;
}
int manner_word(const std::string& name) {
    static const char* const list[] = {"plain", "brisk", "tired", "low", "cross", "merry", "nervous", "drunk", "limping", "strolling", "old"};
    static_assert(sizeof list / sizeof *list == city::kManners, "every manner has its word");
    for (int i = 0; i < city::kManners; ++i) if (name == list[i]) return i;
    return -1;
}
bool rest_day(int day) {                                    // year::holiday() has the same
    const almanac::Date d = almanac::date(day);
    const int k = d.month * 100 + d.day;
    return k == 101 || k == 328 || k == 331 || k == 505 || k == 526 || k == 825 || k == 1225 || k == 1226;
}
namespace {
// Of a day and an hour that belongs to it, 0..48.
bool on_day(const Occasion& o, int day, int count, double hour, bool begun) {
    bool in = false;
    for (const auto& h : o.hours) in = in || (hour >= h.from && hour < h.to);
    if (!in) return false;
    if (begun) return true;
    const almanac::Date d = almanac::date(day);
    // New Year's Day, Good Friday, Christmas Day and Boxing Day: a weekday is none then, and only what keeps holidays goes on.
    const bool shut = day == 0 || day == 86 || day == 358 || day == 359;
    if (o.days && !((o.days >> d.weekday & 1) && !shut) && !((o.days >> 7 & 1) && rest_day(day))) return false;
    bool dated = o.dates.empty();
    for (const auto& q : o.dates) dated = dated || (q.first <= q.last ? day >= q.first && day <= q.last : day >= q.first || day <= q.last);
    if (!dated) return false;
    if (o.chance >= 100) return true;
    uint32_t n = 2166136261u;                               // the same all day, and another one tomorrow
    for (char c : o.id) n = (n ^ uint8_t(c)) * 16777619u;
    n = (n ^ uint32_t(count)) * 16777619u;
    n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 13;
    return int(n % 100u) < o.chance;
}
}
bool due(const Occasion& o, const Moment& now, const World& w) {
    if (!holds(o.when, w)) return false;
    const bool begun = !o.also.empty() && holds(o.also, w);
    return on_day(o, now.day, now.count, now.hour, begun) || on_day(o, (now.day + 364) % 365, now.count - 1, now.hour + 24., begun);
}
int hello_of(const Chat& c, const World& w) {
    for (size_t i = 0; i < c.hello.size(); ++i)
        if (holds(c.hello[i].when, w)) return int(i);
    return -1;
}

int errand_step(const Errand& e, const World& w) {
    int n = 0;
    while (n < int(e.steps.size()) && (w.seen(e.steps[n]) || (n < int(e.other.size()) && !e.other[n].empty() && w.seen(e.other[n])))) ++n;
    return n;
}

int gesture_anim(const std::vector<Gesture>& list, const std::string& name) {
    for (const Gesture& g : list)
        if (g.name == name) return g.anim;
    return -1;
}

void parse(const std::string& text, const std::string& file, Script& s, bool lang) {
    Parser p(s, file, lang);
    p.run(text);
    ++s.files;
}

void check(Script& s) {
    auto bad = [&](const std::string& file, const char* fmt, const std::string& a, const std::string& b) {
        char buf[400];
        snprintf(buf, sizeof buf, fmt, a.c_str(), b.c_str());
        s.problems.push_back(file + ": " + buf);
    };
    auto moves = [&](const std::string& who, const std::string& gesture) {
        const int k = s.npc_index(who);
        if (k >= 0 && s.npcs[k].townsman()) return gesture.empty() || act_word(gesture) != nullptr;
        return gesture.empty() || (who == "lara" ? gesture_anim(s.lara_gestures, gesture) >= 0
                                                 : k < 0 || gesture_anim(s.npcs[k].gestures, gesture) >= 0);
    };
    std::map<std::string,int> topicsPerNpc;
    for(auto& m:s.topics){
        if(s.npc_index(m.npc)<0 || m.type.empty() || m.cue.empty() || m.phases.empty() ||
           ++topicsPerNpc[m.npc]>3)m.valid=false;
        for(auto& phase:m.phases){
            if(phase.when.empty() || phase.line[0].empty())m.valid=false;
            for(const auto& c:phase.when)
                if(c.kind==Cond::kSeen && s.talk_index(c.arg)<0)m.valid=false;
        }
        if(!m.valid)bad(m.file,"[memory %s]: check npc, type, match, conditions, lines and limit of three topics per resident%s",m.id,"");
    }
    // Whom and what the "is" conditions name.
    auto stated = [&](const std::vector<Cond>& when, const std::string& file, const std::string& where) {
        for (const Cond& c : when) {
            if (c.kind != Cond::kIs) continue;
            const State q = state_of(c.arg);
            if ((q.what == State::Near || q.what == State::With) && s.npc_index(q.who) < 0) bad(file, "%s: no [npc %s]", where, q.who);
            if (q.what == State::Driving && !q.who.empty() && s.car_index(q.who) < 0 && q.who.compare(0, 3, "km_")) bad(file, "%s: no [car %s]", where, q.who);
        }
    };
    for (const Talk& t : s.talks) {
        stated(t.when, t.file, "[talk " + t.id + "]");
        if (t.on == Trigger::kHear && s.npc_index(t.target) < 0) bad(t.file, "[talk %s]: no [npc %s]", t.id, t.target);
        if (!t.rings.empty() && std::none_of(t.lines.begin(), t.lines.end(), [&](const Line& l) { return l.speaker == t.rings; })) bad(t.file, "[talk %s]: rings: %s says nothing in it", t.id, t.rings);
        if (t.on == Trigger::kCall && t.target != "home") bad(t.file, "[talk %s]: only the telephone at home rings here, not '%s'", t.id, t.target);
        if (!t.mark.empty() && s.zone_index(t.mark) < 0 && s.npc_index(t.mark) < 0 && s.car_index(t.mark) < 0) bad(t.file, "[talk %s]: where: nothing is called '%s'", t.id, t.mark);
        if (t.at_once && !t.captions) bad(t.file, "[talk %s]: at_once goes with captions%s", t.id, "");
        if (t.captions) for (const Line& l : t.lines) if (l.text.size() > 190) { bad(t.file, "[talk %s]: longer than 190 letters: %s", t.id, l.speaker); break; }
        if (t.captions && t.camera != Shot::kAuto && t.camera != Shot::kNone) bad(t.file, "[talk %s]: captions have no camera%s", t.id, "");
        if ((t.on == Trigger::kEnter || t.on == Trigger::kUse) && s.zone_index(t.target) < 0 &&
            !(t.on == Trigger::kEnter && builtin_place(t.target)))
            bad(t.file, "[talk %s]: no [zone %s]", t.id, t.target);
        if (!t.npc.empty() && s.npc_index(t.npc) < 0) bad(t.file, "[talk %s]: no [npc %s]", t.id, t.npc);
        for (const Line& l : t.lines)
            if (!moves(l.speaker, l.gesture) || (l.speaker.empty() && !l.gesture.empty()))
                bad(t.file, "%s%s", "[talk " + t.id + "]: '" + l.speaker + "' has no gesture ", "'" + l.gesture + "'");
        for (const Line& l : t.lines)
            if (!l.speaker.empty() && l.speaker != "lara" && s.npc_index(l.speaker) < 0)
                bad(t.file, "[talk %s]: '%s' speaks but is not an NPC (lara, an NPC id, or -)", t.id, l.speaker);
        for (const Action& a : t.actions) {
            const bool who = a.kind == Action::kWalk || a.kind == Action::kTurn || a.kind == Action::kMove ||
                             a.kind == Action::kAnim || a.kind == Action::kBefriend || (a.kind == Action::kWait && !a.arg.empty());
            if (who && a.arg != "lara" && s.npc_index(a.arg) < 0)
                bad(t.file, "[talk %s]: '%s' is neither lara nor an [npc]", t.id, a.arg);
            if (a.kind == Action::kAnim && !moves(a.arg, a.gesture))
                bad(t.file, "%s%s", "[talk " + t.id + "]: '" + a.arg + "' has no gesture ", "'" + a.gesture + "'");
            if ((a.kind == Action::kOpen || a.kind == Action::kClose) && s.item_index(a.arg) < 0)
                bad(t.file, "[talk %s]: no [item %s] to open or close", t.id, a.arg);
            if (a.kind == Action::kCar && (s.car_index(a.arg) < 0 || !s.cars[size_t(s.car_index(a.arg))].stalled)) bad(t.file, "[talk %s]: car: no stalled [car %s]", t.id, a.arg);
            if (a.kind == Action::kPlay && s.talk_index(a.arg) < 0) bad(t.file, "[talk %s]: play: no [talk %s]", t.id, a.arg);
        }
        for (const Cond& c : t.when)
            if (c.kind == Cond::kSeen && s.talk_index(c.arg) < 0) bad(t.file, "[talk %s]: seen: no [talk %s]", t.id, c.arg);
        if (!t.reactions.empty() && t.reactions.back().line>=static_cast<int>(t.lines.size()))
            bad(t.file,"[talk %s]: reaction needs a valid line%s",t.id,"");
        if(t.npc.empty() && (!t.performance.empty() || !t.reactions.empty() ||
            std::any_of(t.cuts.begin(),t.cuts.end(),[](const CameraCut& c){return c.partner || c.pair;})))
            bad(t.file,"[talk %s]: paired acting needs an npc%s",t.id,"");
        if (!t.beats.empty() && t.beats.back().line>=static_cast<int>(t.lines.size()))
            bad(t.file, "[talk %s]: beat needs a valid line%s",t.id,"");
        if (!t.cuts.empty() && (t.camera == Shot::kNone || t.cuts.back().line >= static_cast<int>(t.lines.size())))
            bad(t.file, "[talk %s]: cut needs a valid line and enabled camera%s", t.id, "");
        if(!t.cues.empty()){
            if(t.cues.size()!=t.lines.size() || t.camera==Shot::kNone)
                bad(t.file,"[talk %s]: one timed cue per line and camera required%s",t.id,"");
            for(size_t j=0;j<t.cues.size();++j){
                if(std::none_of(t.cuts.begin(),t.cuts.end(),[&](const CameraCut& c){return c.line==int(j) && !c.at;}))
                    bad(t.file,"[talk %s]: cue missing opening shot%s",t.id,"");
                if(!t.cues[j].role.empty() && t.npc!="larson")
                    bad(t.file,"[talk %s]: inn performance needs its host%s",t.id,"");
                if(!t.cues[j].partner.empty() && t.npc.empty())
                    bad(t.file,"[talk %s]: peer mark needs an npc%s",t.id,"");
            }
        }
        if (!t.dub.empty() && t.dub.size() != t.lines.size())
            bad(t.file, "[talk %s]: dub needs one sound id per line%s", t.id, "");
        if (t.camera != Shot::kNone && t.camera != Shot::kView && t.camera != Shot::kPortrait && t.npc.empty() && !t.lines.empty() && !t.captions)
            bad(t.file, "[talk %s]: a camera shot needs an npc (or camera = none)%s", t.id, "");
    }
    auto known = [&](const std::vector<Cond>& when, const std::string& file, const std::string& where) {
        for (const Cond& c : when)
            if (c.kind == Cond::kSeen && s.talk_index(c.arg) < 0) bad(file, "%s: seen: no [talk %s]", where, c.arg);
        stated(when, file, where);
    };
    for (Occasion& o : s.occasions) {
        if (o.cast.empty()) bad(o.file, "[occasion %s]: nobody is cast%s", o.id, "");
        if (o.hours.empty()) o.hours.push_back({0., 24.});
        known(o.when, o.file, "[occasion " + o.id + "]");
        known(o.also, o.file, "[occasion " + o.id + "]");
        for (const Cast& c : o.cast) {
            const int k = s.npc_index(c.npc);
            if (k < 0 || s.npcs[k].citizen) { bad(o.file, "[occasion %s]: no [npc %s] to cast", o.id, c.npc); continue; }
            s.npcs[k].guest = true;
            if (!c.placed && (!s.npcs[k].has_near || s.npcs[k].townsman())) bad(o.file, "[occasion %s]: %s has no place", o.id, c.npc);
        }
    }
    for (const Chat& c : s.chats) {
        const std::string where = "[chat " + c.npc + "]";
        if (s.npc_index(c.npc) < 0) bad(c.file, "%s: no such [npc]%s", where, "");
        if (c.hello.empty() || !c.hello.back().when.empty() || c.bye.empty() || !c.bye.back().when.empty())
            bad(c.file, "%s: needs a hello and a bye, the last of each without conditions%s", where, "");
        for (const auto* list : {&c.hello, &c.rows, &c.bye})
            for (const ChatLine& l : *list) {
                known(l.when, c.file, where);
                if (!l.talk.empty() && s.talk_index(l.talk) < 0) bad(c.file, "%s: scene: no [talk %s]", where, l.talk);
            }
    }
    // JOY lists: the map indexes the primary talk even when an alternative can finish the step.
    auto refused = [&](const Errand& e) {
        if (s.npc_index(e.npc) < 0 || e.steps.size() < 2 || e.title.empty()) {
            bad(e.file, "[errand %s]: refused, needs an npc, a title and two steps or more%s", e.id, "");
            return true;
        }
        for (const auto* list : {&e.steps, &e.other}) for (const auto& t : *list) {
            if (list == &e.other && t.empty()) continue;
            if (t.empty() || s.talk_index(t) < 0) {
                bad(e.file, "[errand %s]: refused, no [talk %s]", e.id, t);
                return true;
            }
        }
        return false;
    };
    s.errands.erase(std::remove_if(s.errands.begin(), s.errands.end(), refused), s.errands.end());
    for (const Walk& q : s.walks) {
        const std::string where = "[walk " + q.id + "]";
        const int k = s.npc_index(q.npc);
        if (k < 0 || !s.npcs[k].townsman()) bad(q.file, "%s: '%s' is nobody the city draws", where, q.npc);
        if (q.when.empty() || q.over.empty() || q.way.size() < 2) bad(q.file, "%s: needs when, a way and over%s", where, "");
        known(q.when, q.file, where);
    }
    for (const Strain& q : s.watches) {
        const std::string where = "[watch " + q.id + "]";
        if (q.when.empty() || q.over.empty() || (!(q.seconds > 0) + !q.knocks + q.seer.empty()) != 2) bad(q.file, "%s: needs when, over and one of seconds, knocks, seen_by%s", where, "");
        if (!q.seer.empty() && s.npc_index(q.seer) < 0) bad(q.file, "%s: no [npc %s]", where, q.seer);
        if (!q.lit && (!q.windows.empty() || !q.shade.empty())) bad(q.file, "%s: windows and shade need seen_by with lit%s", where, "");
        for (const auto* zones : {&q.windows, &q.shade}) for (const auto& z : *zones)
            if (s.zone_index(z) < 0) bad(q.file, "%s: no [zone %s]", where, z);
        known(q.when, q.file, where);
    }
    for (const Wheels& c : s.cars) {
        if (c.kind.empty() || (!c.x && !c.z)) bad(c.file, "[car %s]: needs a kind and a place%s", c.id, "");
        known(c.when, c.file, "[car " + c.id + "]");
    }
    for (const Prop& c : s.props) {
        if (c.model.empty() || (!c.x && !c.z)) bad(c.file, "[prop %s]: needs a model and a place%s", c.id, "");
        known(c.when, c.file, "[prop " + c.id + "]");
    }
    for (const StageSet& t : s.stages)
        if (!t.floor || t.house.empty() || t.room < 0) bad(t.file, "[stage %s]: needs seat, floor, room and house%s", t.id, "");
    for (const Npc& n : s.npcs) {
        if (n.object < 0 && !n.citizen && !n.townsman()) bad(n.file, "[npc %s]: no object%s", n.id, "");
        if (!n.greet.empty() && gesture_anim(n.gestures, n.greet) < 0) bad(n.file, "[npc %s]: greet: no gesture '%s'", n.id, n.greet);
        if (!n.greet.empty() && n.greet_at > n.look) bad(n.file, "[npc %s]: greet farther away than it looks at her%s", n.id, "");
        if (!n.route.empty()) {
            if (n.route.size() < 2) bad(n.file, "[npc %s]: route needs at least two way points%s", n.id, "");
            if (n.anim_walk < 0 && !n.townsman()) bad(n.file, "[npc %s]: route needs a walk animation%s", n.id, "");
            for (size_t i = 0; i < n.route.size(); ++i) {
                const Waypoint& p = n.route[i];
                const Waypoint& q = n.route[(i + 1) % n.route.size()];
                if (n.route.size() > 1 && std::hypot(p.x - q.x, p.z - q.z) < 1.0 / 1024)
                    bad(n.file, "[npc %s]: route has adjacent duplicate way points%s", n.id, "");
            }
        }
    }
    for (const Zone& z : s.zones)
        if (builtin_place(z.id)) bad(z.file, "[zone %s]: reserved built-in place%s", z.id, "");
    for (const Barrier& b : s.barriers)
        if (b.cx1 == 0 && b.cz1 == 0) bad(b.file, "[barrier %s]: no cells%s", b.id, "");
    for (const Item& i : s.items)
        if (i.object < 0 || !i.has_near) bad(i.file, "[item %s]: needs object and near%s", i.id, "");
}

bool holds(const std::vector<Cond>& when, const World& w) {
    for (const Cond& c : when) {
        bool v = false;
        switch (c.kind) {
            case Cond::kOwns: v=w.owns(c.arg)>=c.count; break; // JOY account
            case Cond::kMoney: v=w.money()>=c.count*100; break;
            case Cond::kFlag: v = w.flag(c.arg); break;
            case Cond::kHas: {
                const int o = item_object(c.arg);
                v = o >= 0 && w.has(o);
                break;
            }
            case Cond::kSeen: v = w.seen(c.arg); break;
            case Cond::kFinished: v = w.finished(chapter_number(c.arg)); break;
            case Cond::kIs: v = w.is(c.arg); break;
        }
        if (v == c.neg) return false;
    }
    return true;
}

int current_phase(const QuestTopic& topic,int level,const World& w){
    if(!topic.valid || (topic.level>=0 && topic.level!=level))return -1;
    for(size_t i=0;i<topic.phases.size();++i)
        if(!topic.phases[i].when.empty() && holds(topic.phases[i].when,w))return int(i);
    return -1;
}

bool topic_matches(std::wstring cue,std::wstring question){
    for(auto& c:cue)if(c>=L'A' && c<=L'Z')c+=32;
    for(auto& c:question)if(c>=L'A' && c<=L'Z')c+=32;
    size_t pos=0;
    while(pos<cue.size()){
        const size_t end=cue.find(L'|',pos);
        const auto term=cue.substr(pos,end-pos);
        if(!term.empty() && question.find(term)!=std::wstring::npos)return true;
        if(end==std::wstring::npos)break;
        pos=end+1;
    }
    return false;
}

int item_object(const std::string& name) {
    for (const ItemName& i : kItems)
        if (name == i.name) return i.object;
    return -1;
}

int outfit_number(const std::string& name) {
    if (name == "classic") return 1;
    if (name == "gym") return 2;
    if (name == "bloody") return 13;
    int n = 0;
    for (char c : name) {
        if (c < '0' || c > '9' || n > 100) return -1;
        n = n * 10 + (c - '0');
    }
    return !name.empty() && n >= 1 && n <= 14 ? n : -1;
}

int pick(const Script& s, int level, Trigger on, const std::string& target, const World& w) {
    for (size_t i = 0; i < s.talks.size(); ++i) {
        const Talk& t = s.talks[i];
        if (t.on != on || (t.level >= 0 && t.level != level)) continue;
        if (on != Trigger::kAuto && t.target != target) continue;
        if ((t.once || on == Trigger::kAuto) && w.seen(t.id)) continue;
        if (holds(t.when, w)) return static_cast<int>(i);
    }
    return -1;
}

void load_dir(const wchar_t* dir, const wchar_t* lang, Script& s) {
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW fd;
    const std::wstring pattern = std::wstring(dir) + L"\\*.quest";
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::wstring n = fd.cFileName;
            const std::wstring stem = n.substr(0, n.size() - 6);
            if (stem.find(L'.') == std::wstring::npos) names.push_back(stem);   // name.ko.quest: a language file
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(names.begin(), names.end());
    for (const std::wstring& n : names) {
        std::string text;
        if (read_file(std::wstring(dir) + L"\\" + n + L".quest", &text, s)) parse(text, narrow(n) + ".quest", s, false);
        else s.problems.push_back(narrow(n) + ".quest: cannot read it");
    }
    check(s);
    if (!lang || !*lang || _wcsicmp(lang, L"en") == 0) return;
    for (const std::wstring& n : names) {
        std::string text;
        const std::wstring f = n + L"." + lang + L".quest";
        if (read_file(std::wstring(dir) + L"\\" + f, &text, s)) parse(text, narrow(f), s, true);
    }
}

const wchar_t* language_of(int game_language, bool korean_in_japanese) {
    static const wchar_t* const kLang[] = {L"en", L"de", L"fr", L"it", L"es", L"cs", L"fi", L"el", L"hu", L"nl",
                                           L"pl", L"pt", L"ru", L"uk", L"sk", L"sv", L"tr", L"da", L"ja", L"cn"};
    constexpr int kJapanese = 18;
    if (game_language < 0 || game_language >= static_cast<int>(sizeof kLang / sizeof kLang[0])) return L"en";
    return game_language == kJapanese && korean_in_japanese ? L"ko" : kLang[game_language];
}

std::wstring talk_prompt(const Script& s, const std::wstring& name) {
    std::wstring t = s.ui_talk;
    const size_t at = t.find(L"{name}");
    return at == std::wstring::npos ? t : t.replace(at, 6, name);
}

uint64_t dir_stamp(const wchar_t* dir) {
    uint64_t stamp = 0;
    WIN32_FIND_DATAW fd;
    const std::wstring pattern = std::wstring(dir) + L"\\*.quest";
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        const uint64_t t = (static_cast<uint64_t>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
        stamp = stamp * 1099511628211ull ^ t ^ fd.nFileSizeLow;   // any file added, removed, or written
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return stamp;
}

}  // namespace quest
}  // namespace trmod
