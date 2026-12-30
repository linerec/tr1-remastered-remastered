// What stands over the picture in play: what quest.cpp publishes (QuestUi) and what the machines, the rooms and the
// vehicles have to say (hud.h), drawn in the mod's one look (look.h) into two layered windows over the game's client area:
//   * the lower one: the letterbox's lower bar, whoever speaks, the one line of keys, a list she chooses from, voices;
//   * the upper one: the letterbox's upper bar, a job's clock, notes, her loss, the skip bar;
//   * the fade window: black over the whole client area, as dark as a talk's `fade` has it (under the other two).
// Laid out on a 1920 x 1080 design scaled to the window (centred); the bars span the whole width. A window is only as
// large as what it shows, is drawn again only when its picture changes, and is hidden when it shows nothing, when the
// game is not in front, or while a TRR menu, the map or the weapon wheel is open.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include <string>
#include <vector>

#include "common.h"
#include "hud.h"
#include "look.h"
#include "quest.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace trmod {

namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
QuestUi g_shared;

// ------------------------------------------------------------------------------------------------- drawing
//
// One look (look.h) and one place for each kind of thing (docs/SCREEN.md):
//   speech      whoever speaks, in the middle, its foot always on the same line;
//   the keys    one line of them, under it;
//   a list      what she can choose, at the right, so that she and whoever stands before her are seen;
//   voices      overheard ones, at the left, over the minimap;
//   the top     a job's clock, then a note; her loss at the left, the skip bar at the right.

using Gdiplus::Bitmap;
using Gdiplus::Graphics;
using Gdiplus::RectF;
using look::Page;

constexpr float kBar = 92.0f;            // letterbox bar height (of 1080 lines)

// How far each animation is in (0..1), worked out by the overlay thread from the clock.
struct Anim {
    float bars = 0, box = 0, prompt = 0, note = 0, impact = 0;
};
float ease(float t) { return t * t * (3 - 2 * t); }

bool korean(const QuestUi& u) { return !_wcsicmp(u.font, L"Malgun Gothic") || quest_in_korean(); }

// "\u2191\u2193  Choose       E  Say it": hints written with their keys in them, as some still are, made into keys.
std::wstring keyed(const std::wstring& t) {
    std::wstring out;
    size_t i = 0;
    while (i < t.size()) {
        while (i < t.size() && t[i] == L' ') ++i;
        size_t e = t.find(L"   ", i);                                // three spaces part one from the next
        if (e == std::wstring::npos) e = t.size();
        std::wstring part = t.substr(i, e - i);
        i = e;
        if (part.empty()) continue;
        const size_t gap = part.find(L' ');
        std::wstring head = part.substr(0, gap);
        const bool key = gap != std::wstring::npos && part[0] != L'{' &&
                         (head == L"E" || head == L"R" || head == L"Enter" || head == L"Esc" || head == L"\u2191\u2193" || head == L"\u2190\u2192");
        if (key) {
            size_t from = gap;
            while (from < part.size() && part[from] == L' ') ++from;
            part = hud::token(head) + L" " + part.substr(from);
        }
        out += (out.empty() ? L"" : L"      ") + part;
    }
    return out;
}

// ---- speech
struct Speech {
    std::wstring who, words;
    int typed = -1;                      // so many of its characters are there yet; -1: all
    float done = -1;                     // spoken so far, 0..1: long words by pieces of two lines; -1: all at once
    uint32_t ink = look::Paper;
    float alpha = 1;
    bool low = false;                    // in the strip under a sheet: smaller and wider
    bool plate = true;                   // false: it stands on one with the keys
};
// Returns the line where it begins, for what stands over it.
float draw_speech(const Page& page, const Speech& s, float foot) {
    if (s.words.empty()) return foot;
    Page p = page;
    p.a *= s.alpha;
    const float kWide = s.low ? 1560.f : 1130.f, kRow = s.low ? 38.f : 46.f, kName = s.low ? 30.f : 38.f, kPad = 30, size = s.low ? look::Body : look::Speech;
    std::vector<std::wstring> rows = look::level(p, s.words, size, kWide);
    float widest = 0;                    // of all of it, so that the plate stands still while the pieces change
    for (const auto& r : rows) widest = std::fmax(widest, look::width(p, r, size));
    if ((s.done >= 0 || s.low) && rows.size() > 2) {
        const std::wstring now = hud::piece(rows, (std::max)(0.f, s.done), 2);
        rows.clear();
        for (size_t i = 0; i <= now.size();) {
            const size_t e = (std::min)(now.find(L'\n', i), now.size());
            rows.push_back(now.substr(i, e - i));
            i = e + 1;
        }
    }
    const bool named = !s.who.empty();
    if (named) widest = std::fmax(widest, look::width(p, s.who, look::Name, look::Strong));
    const float w = widest + 2 * kPad, h = (s.low ? 20 : 28) + (named ? kName : 0) + kRow * float(rows.size()), x = 960 - w / 2, y = foot - h;
    if (s.plate) look::plate(p, x, y, w, h, look::Quiet);
    float cy = y + (s.low ? 10 : 14);
    if (named) {
        look::centred(p, s.who, 960, cy + kName / 2, look::Name, look::Gold, 1, look::Strong);
        cy += kName;
    }
    int left = s.typed;
    for (const auto& r : rows) {
        const float from = 960 - look::width(p, r, size) / 2;
        const std::wstring there = s.typed < 0 ? r : r.substr(0, size_t((std::max)(0, (std::min)(left, int(r.size())))));
        look::line(p, there, from, cy + kRow / 2, size, s.ink);
        if (s.typed >= 0) left -= int(r.size()) + 1;
        cy += kRow;
    }
    return y;
}

// ---- an answer is being written: three points that take turns, what is going on, and for how long
void draw_writes(const Page& p, const QuestUi::TownPanel& t, float foot) {
    const float secs = float(t.writes) / 30.f;
    const std::wstring words = t.working, clock = std::to_wstring(int(secs) + 1);
    constexpr float kDots = 92, kHigh = 54, kPad = 26;
    const float text = look::width(p, words, look::Body), num = look::width(p, L"00", look::Body), w = kPad + kDots + text + 24 + num + kPad, x = 960 - w / 2, y = foot - kHigh;
    look::plate(p, x, y, w, kHigh, look::Quiet);
    for (int i = 0; i < 3; ++i) {
        const float turn = secs * 1.25f - float(i) * .22f, k = .5f + .5f * std::cos((turn - std::floor(turn)) * 6.2831853f), r = 4.5f + 4.f * k * k;
        look::box(p, x + kPad + 10 + 26.f * float(i) - r, y + kHigh / 2 - r, 2 * r, 2 * r, look::Gold, .35f + .65f * k * k, r);
    }
    look::line(p, words, x + kPad + kDots, y + kHigh / 2, look::Body, look::Paper);
    look::right(p, clock, x + w - kPad, y + kHigh / 2, look::Body, look::Soft);
}

// ---- the one line of keys
void draw_keys(const Page& page, const std::wstring& t, float alpha, float cy, bool plate) {
    if (t.empty() || alpha <= 0) return;
    Page p = page;
    p.a *= alpha;
    constexpr float kMost = 1700;
    float size = look::Body, w = look::width(p, t, size);
    std::vector<std::wstring> rows{t};
    if (w > kMost) {                     // smaller, then in two
        size = look::Small;
        w = look::width(p, t, size);
        if (w > kMost) {
            size_t cut = std::wstring::npos;
            for (size_t at = t.find(L"      "); at != std::wstring::npos; at = t.find(L"      ", at + 6))
                if (cut == std::wstring::npos || std::abs(int(at) - int(t.size() / 2)) < std::abs(int(cut) - int(t.size() / 2))) cut = at;
            if (cut != std::wstring::npos) rows = {t.substr(0, cut), t.substr(cut + 6)};
            w = 0;
            for (const auto& r : rows) w = std::fmax(w, look::width(p, r, size));
        }
    }
    const float row = size * 1.62f, h = row * float(rows.size()) + 14;
    if (plate) look::plate(p, 960 - w / 2 - 24, cy - h / 2, w + 48, h);
    for (size_t i = 0; i < rows.size(); ++i)
        look::centred(p, rows[i], 960, cy - row * (float(rows.size()) - 1) / 2 + row * float(i), size, look::Paper);
}

// ---- a list at the right
std::vector<RectF> g_rows;                      // where they stand in the game's picture (the overlay's thread; taken as it measures)
void draw_list(const Page& p, const hud::Panel& l, float foot) {
    if (p.reach) g_rows.clear();
    constexpr float kLeast = 420, kMost = 700, kPad = 26, kRow = 47, kStep = 38;
    float w = kLeast;
    const auto fits = [&](float inner) { w = (std::max)(w, (std::min)(kMost, inner + 2 * kPad)); };
    if (!l.title.empty()) fits(look::width(p, l.title, look::Head, look::Strong) + (l.side.empty() ? 0 : 40 + look::width(p, l.side, look::Body)));
    if (!l.under.empty()) fits(look::width(p, l.under, look::Small));
    bool turns = false;
    float values = 0;
    for (const auto& r : l.rows) {
        turns = turns || r.turns;
        if (!r.value.empty()) values = (std::max)(values, look::width(p, r.value, look::Body) + (r.turns ? 56.f : 0.f));
    }
    for (const auto& r : l.rows) fits(14 + look::width(p, r.text, look::Body) + (values > 0 ? values + 34 : 0));
    const float inner = w - 2 * kPad, words = inner - 14 - (values > 0 ? values + 34 : 0);
    // Rows that need two lines have them; what is under the list has room for its two whatever is chosen.
    std::vector<std::vector<std::wstring>> text;
    float h = 20;
    if (!l.title.empty()) h += 50;
    if (!l.under.empty()) h += 36;
    if (!l.title.empty() || !l.under.empty()) h += 8;
    for (const auto& r : l.rows) {
        text.push_back(look::wrap(p, r.text, look::Body, words, 2));
        h += kRow + kStep * float(text.back().size() - 1);
    }
    const auto about = l.foot.empty() ? std::vector<std::wstring>() : look::wrap(p, l.foot, look::Small, inner, 3);
    if (!about.empty()) h += 18 + 33 * float((std::max)(size_t(2), about.size()));
    h += 16;
    const float x = 1920 - look::Margin - w, y = std::fmax(look::Margin, foot - h);
    look::plate(p, x, y, w, h, look::Plate, true);
    float cy = y + 20;
    if (!l.title.empty()) {
        const float side = l.side.empty() ? 0 : look::right(p, l.side, x + w - kPad, cy + 24, look::Body, look::Paper);
        look::fitted(p, l.title, x + kPad, cy + 24, inner - side - (side > 0 ? 24 : 0), look::Head, look::Gold, 1, look::Strong);
        cy += 50;
    }
    if (!l.under.empty()) { look::fitted(p, l.under, x + kPad, cy + 16, inner, look::Small, look::Soft); cy += 36; }
    if (!l.title.empty() || !l.under.empty()) cy += 8;
    for (size_t i = 0; i < l.rows.size(); ++i) {
        const auto& r = l.rows[i];
        const bool on = int(i) == l.at;
        const float high = kRow + kStep * float(text[i].size() - 1);
        if (p.reach) g_rows.push_back(RectF(p.X(x), p.Y(cy), w * p.s, high * p.s));
        if (on) {
            look::box(p, x + 12, cy, w - 24, high, look::Gold, .17f, 6);
            look::box(p, x + 12, cy + 8, 4, high - 16, look::Gold, 1, 2);
        }
        const uint32_t ink = r.off ? look::Faint : on ? look::Gold : look::Paper;
        for (size_t k = 0; k < text[i].size(); ++k) look::line(p, text[i][k], x + kPad + 8, cy + kRow / 2 + kStep * float(k), look::Body, ink);
        if (!r.value.empty()) {
            const float end = x + w - kPad;
            if (r.turns && on) {
                look::line(p, L"\u2039", end - values, cy + kRow / 2, look::Body, look::Gold);
                look::right(p, L"\u203a", end, cy + kRow / 2, look::Body, look::Gold);
            }
            if (turns) look::centred(p, r.value, end - values / 2, cy + kRow / 2, look::Body, ink);
            else look::right(p, r.value, end, cy + kRow / 2, look::Body, r.off ? look::Faint : on ? look::Gold : look::Soft);
        }
        cy += high;
    }
    if (!about.empty()) {
        cy += 9;
        look::box(p, x + kPad, cy, inner, 1.5f, look::Paper, .16f);
        cy += 9;
        for (const auto& r : about) { look::line(p, r, x + kPad, cy + 16, look::Small, look::Soft); cy += 33; }
    }
}

// What she types: over the line of keys, where speech stands.
float draw_typing(const Page& p, const QuestUi::TownPanel& t, float foot) {
    constexpr float w = 1200, x = 960 - w / 2, kPad = 30;
    std::vector<std::wstring> offer;
    for (int k = 0; k < 3; ++k) if (t.rows[k][0]) offer.push_back(t.rows[k]);
    auto rows = look::wrap(p, t.text, look::Speech, w - 2 * kPad - 36);
    if (rows.size() > 2) rows.erase(rows.begin(), rows.end() - 2);   // the end of it, where she is
    const float field = 22 + 46 * float(rows.size()), h = 62 + field + (offer.empty() ? 0 : 12 + 40 * float(offer.size())) + 20, y = foot - h;
    look::plate(p, x, y, w, h, look::Plate, true);
    look::fitted(p, t.title, x + kPad, y + 34, w - 2 * kPad, look::Name, look::Gold, 1, look::Strong);
    float cy = y + 62;
    look::box(p, x + kPad, cy, w - 2 * kPad, field, 0x05090C, .55f, 6);
    for (size_t i = 0; i < rows.size(); ++i) look::line(p, rows[i], x + kPad + 18, cy + 11 + 23 + 46 * float(i), look::Speech, look::Paper);
    cy += field + 12;
    for (const auto& o : offer) { look::fitted(p, o, x + kPad + 18, cy + 18, w - 2 * kPad - 36, look::Body, look::Soft); cy += 40; }
    return y;
}

// Recent voices at the left edge, the newest at the bottom.
void draw_heard(const Page& p, const QuestUi& u, float foot) {
    constexpr float x = look::Margin, w = 480, kPad = 18;
    float y = foot;
    for (int j = 0; j < 3; ++j) {
        const auto& line = u.heard[j];
        if (!line.serial) continue;
        const auto rows = look::wrap(p, line.text, look::Small + 1, w - 2 * kPad, j ? 2 : 3);
        const float h = 20 + 32 + 33 * float(rows.size());
        y -= h;
        if (y < 330) break;
        Page q = p;
        q.a *= 1.f - .2f * float(j);
        look::plate(q, x, y, w, h, look::Quiet);
        look::fitted(q, line.name, x + kPad, y + 26, w - 2 * kPad, look::Small, look::Gold, 1, look::Strong);
        for (size_t k = 0; k < rows.size(); ++k) look::line(q, rows[k], x + kPad, y + 58 + 33 * float(k), look::Small + 1, look::Paper);
        y -= 8;
    }
}

hud::Panel list_of(const QuestUi::TownPanel& t) {
    hud::Panel l;
    l.at = t.selected;
    if (t.mode == 4) {
        for (int i = 0; i < (std::min)(t.choices, int(QuestUi::TownPanel::mostChoices)); ++i) {
            std::wstring row = t.choice[i], price;              // "..., 80 pence": the price at the end of the line
            const size_t cut = row.rfind(L", ");
            if (cut != std::wstring::npos && cut + 3 < row.size() && row[cut + 2] >= L'0' && row[cut + 2] <= L'9') {
                price = row.substr(cut + 2);
                row.resize(cut);
            }
            l.rows.push_back({row, price, false, false});
        }
        return l;
    }
    l.title = t.title;
    l.side = t.pages > 1 ? std::to_wstring(t.page + 1) + L" / " + std::to_wstring(t.pages) : L"";
    l.foot = t.text;
    for (int i = 0; i < QuestUi::TownPanel::pageSize; ++i) {
        const std::wstring row(t.rows[i]);
        const auto split = row.find(L'\t');
        if (split != std::wstring::npos) l.rows.push_back({row.substr(0, split), row.substr(split + 1), t.fixed[i], !t.fixed[i]});
    }
    return l;
}

// The rhythm of a fight: its words, and where the hand of the clock is.
void draw_beat(const Page& p, const QuestUi& u) {
    const bool bar = u.beat_end > 0 && u.beat_end < 32;
    const float w = (std::max)(412.f, look::width(p, u.prompt, look::Body, look::Strong)), x = 960 - w / 2, y = look::PromptMiddle - (bar ? 44.f : 30.f);
    look::plate(p, x - 24, y, w + 48, bar ? 88.f : 60.f);
    look::centred(p, u.prompt, 960, y + 30, look::Body, look::Gold, 1, look::Strong);
    if (!bar) return;
    // The cursor and illuminated intervals are derived from the same simulation tick as contact.
    const float step = w / (u.beat_end + 1);
    const bool lit = u.beat >= 0 && u.beat <= u.beat_end && (u.beat_windows & (1u << u.beat));
    look::box(p, x, y + 61, w, 8, look::Paper, .26f);
    for (int i = 0; i <= u.beat_end; ++i)
        if (u.beat_windows & (1u << i)) look::box(p, x + i * step, y + 61, step + .3f, 8, look::Gold, lit ? 1.f : .62f);
    if (u.beat >= 0) {
        const float cx = x + (u.beat + .5f) * step, r = lit ? 12.f : 9.f;
        look::box(p, cx - r, y + 65 - r, 2 * r, 2 * r, look::Paper, 1, r);
    }
}

// Everything at the bottom and in the middle of the picture.
void draw_bottom(const Page& p, const QuestUi& u, const hud::Seen& h, const Anim& a, ULONGLONG now) {
    if (a.bars > 0) look::box(p, p.left - 1, p.bottom - kBar * ease(a.bars), p.right - p.left + 2, kBar * ease(a.bars) + 2, 0, .93f);
    const bool talks = u.town.mode && !u.scene && !u.box, line = a.box > 0 && u.text[0];
    const bool low = h.reads && !u.scene && !u.box && !talks;      // something to read fills the picture: all of it goes into the strip below
    float foot = low ? look::LowFoot : look::SpeechFoot, top = foot;
    std::wstring keys;
    float keys_in = 1;
    bool own = true;                         // the keys have a plate of their own
    // ---- one speaker at a time: a quest's talk, a talk in town, a machine or a room, somebody in the street
    if (line) {
        Speech s;
        s.who = u.speaker;
        s.words = u.text;
        s.typed = quest_ui_shown(u, now);
        s.alpha = ease(a.box);
        top = draw_speech(p, s, foot);
        if (s.typed >= int(wcslen(u.text)) && now >= u.line_ms) keys = u.counter[0] ? std::wstring(u.counter) : std::wstring(L"{use} ") + (u.more ? u.next : u.close); // JOY account
        keys_in = s.alpha;
    } else if (talks) {
        const auto& t = u.town;
        keys = keyed(t.hint);
        if (t.mode == 1) top = draw_typing(p, t, foot);
        else if (t.mode == 2) draw_list(p, list_of(t), foot);
        else {
            Speech s;
            s.who = t.title;
            s.words = t.text;
            top = draw_speech(p, s, foot);
            if (t.mode == 4 && t.writes) draw_writes(p, t, top - (top < foot ? 12.f : 0.f));
            if (t.mode == 4 && t.choices) draw_list(p, list_of(t), (std::min)(foot, top - 14));
        }
    } else if (u.bicycle && !u.scene && !u.box) {
        Speech s;
        s.words = L"Ah... here we go again.";
        draw_speech(p, s, 1080 - kBar - 20);
        return;
    } else if (h.speaks && !u.scene) {
        Speech s;
        s.who = h.said.who;
        s.words = h.said.words;
        s.done = h.said.done;
        if (h.said.ink) s.ink = h.said.ink;
        s.low = low;
        if (!h.keys.empty() && !u.prompt[0] && !h.has_panel) {      // what it says and its keys: one plate for both
            RectF r;
            Page m = p;
            m.reach = &r;
            draw_speech(m, s, foot);
            draw_keys(m, h.keys, 1, low ? look::LowMiddle : look::PromptMiddle, true);
            look::plate(p, (r.X - p.ox) / p.s, (r.Y - p.oy) / p.s, r.Width / p.s, r.Height / p.s, look::Quiet);
            s.plate = own = false;
        }
        top = draw_speech(p, s, foot);
    } else if (!u.scene && u.ambient[0]) {
        Speech s;
        s.who = u.resident;
        s.words = u.ambient;
        s.low = low;
        top = draw_speech(p, s, foot);
    }
    if (u.street[0] && (u.street_reply || (!talks && !line && !h.speaks && !u.scene && !u.ambient[0] && !h.has_panel))) {
        Speech voice;
        voice.words=u.street;
        voice.low=true;
        top=draw_speech(p,voice,(std::min)(foot,top-14));
    }
    if (h.has_panel && !u.scene && !talks) draw_list(p, h.panel, (std::min)(foot, top - (top < foot ? 14 : 0)));
    // ---- one line of keys: the panel that has them, else what the action key would do, else a machine's or a room's
    if (keys.empty() && !line && !talks) {
        if (h.has_panel) keys = h.keys;
        else if (u.prompt[0] && a.prompt > 0) {
            if (u.beat_end != 0) { draw_beat(p, u); return; }
            keys = u.prompt[0] == L'{' ? std::wstring(u.prompt) : std::wstring(L"{use} ") + u.prompt;
            keys_in = ease(a.prompt);
        } else if (!u.scene) keys = h.keys;
    }
    draw_keys(p, keys, keys_in, u.scene ? p.bottom - kBar / 2 : low ? look::LowMiddle : look::PromptMiddle, !u.scene && own);
    if (u.heard[0].serial && !low && !u.bicycle && !u.scene && !u.box && !talks && u.beat < 0)
        draw_heard(p, u, (std::min)((std::min)(h.corner - 14, 1080 - look::Margin), top < foot ? top - 14 : 1080.f));
}

bool watched(const QuestUi& u) { return u.watch[0] && !u.scene && !u.box; }
void draw_top(const Page& p, const QuestUi& u, const hud::Seen& h, const Anim& a) {
    if (a.bars > 0) look::box(p, p.left - 1, p.top - 1, p.right - p.left + 2, kBar * ease(a.bars) + 1, 0, .93f);
    if (u.skip_hold > 0.0f) {
        const float k = u.skip_hold > 1.0f ? 1.0f : u.skip_hold;
        Page q = p;
        q.a *= std::fmin(1.0f, k / 0.12f);
        const std::wstring t = std::wstring(L"{space} ") + (u.skip_label[0] ? u.skip_label : L"Hold to skip");
        const float w = look::width(q, t, look::Small), x = 1920 - look::Margin - w - 22, y = 20;
        look::plate(q, x - 22, y, w + 44, 60);
        look::line(q, t, x, y + 26, look::Small, look::Paper);
        look::box(q, x, y + 50, w, 4, look::Paper, .26f, 2);
        look::box(q, x, y + 50, w * k, 4, look::Gold, 1, 2);
    }
    if (a.impact > 0 && !u.scene && !u.bicycle && !h.reads) {
        Page q = p;
        q.a *= a.impact;
        constexpr float x = look::Margin + 20, y = 100, w = 290;
        look::plate(q, x - 20, y, w + 40, 76);
        look::line(q, L"\u2212" + std::to_wstring(u.injury), x, y + 30, look::Head, look::Red, 1, look::Strong);
        look::right(q, std::to_wstring(u.health) + L" HP", x + w, y + 30, look::Body, look::Paper);
        const auto bar = [&](uint32_t c, float alpha, int hp) { look::box(q, x, y + 56, w * std::fmin(1.f, std::fmax(0.f, hp * .001f)), 7, c, alpha, 3); };
        bar(look::Paper, .26f, 1000);
        bar(look::Red, 1, u.health + u.injury);
        bar(look::Paper, 1, u.health);
    }
    float y = a.bars > 0 ? kBar + 22 : look::Margin - 24;
    // What lasts stands in the middle; beside a sheet, or in the corner over a near look, while there is something to read.
    const bool low = h.reads && !u.scene && !u.box && !u.town.mode;
    const bool beside = low && h.side >= 352;
    const float space = beside ? (std::min)(420.f, h.side - 92) : low ? 420.f : 1300.f;
    const auto middle = [&](float w) { return !low ? 960.f : beside ? p.left + h.side - 16 - 26 - w / 2 : look::Margin + w / 2; };
    if (!h.clock.empty() && !u.scene) {          // a job's time; when it is over, its medal's colour
        static const uint32_t metal[] = {look::Red, 0xD79A62, 0xCBD3DA, look::Gold};
        const float w = (std::min)(space, look::width(p, h.clock, look::Body, look::Strong)), at = middle(w);
        look::plate(p, at - w / 2 - 26, y, w + 52, 58);
        look::fitted(p, h.clock, at - w / 2, y + 29, w + 2, look::Body, h.medal >= 0 ? metal[(std::min)(3, h.medal)] : look::Paper, 1, look::Strong);
        y += 58 + 12;
    }
    if (watched(u)) {                            // what lasts: a cake that has to arrive, a clock that runs
        const bool bar = u.watch_share > 0;      // without a measure (somebody looks out for her) only the words
        const float tw = (std::min)((std::min)(1000.f, space), look::width(p, u.watch, look::Body)), w = std::fmax(tw, bar ? 260.f : 0.f), high = bar ? 70.f : 58.f, at = middle(w);
        look::plate(p, at - w / 2 - 26, y, w + 52, high);
        look::fitted(p, u.watch, at - tw / 2, y + 29, tw + 2, look::Body, look::Paper);
        if (bar) {
            look::box(p, at - w / 2, y + 54, w, 5, look::Paper, .26f, 2.5f);
            look::box(p, at - w / 2, y + 54, w * std::fmin(1.f, u.watch_share), 5, u.watch_share > .25f ? look::Gold : look::Red, 1, 2.5f);
        }
        y += high + 12;
    }
    const auto note = [&](const std::wstring& label, const std::wstring& t, float alpha) {
        Page q = p;
        q.a *= alpha;
        const auto rows = look::level(q, t, look::Body, 1040, 3);
        float w = label.empty() ? 0 : look::width(q, label, look::Small, look::Strong);
        for (const auto& r : rows) w = std::fmax(w, look::width(q, r, look::Body));
        const float h_ = 24 + (label.empty() ? 0 : 34) + 41 * float(rows.size());
        look::plate(q, 960 - w / 2 - 30, y, w + 60, h_);
        float cy = y + 12;
        if (!label.empty()) { look::centred(q, label, 960, cy + 17, look::Small, look::Gold, 1, look::Strong); cy += 34; }
        for (const auto& r : rows) { look::centred(q, r, 960, cy + 20, look::Body, look::Paper); cy += 41; }
        y += h_ + 12;
    };
    if (low) return;                             // notes wait (tick)
    if (a.note > 0 && u.note[0]) note(u.quest, u.note, a.note);
    if (!h.note.empty()) note(L"", h.note, std::fmin(1.f, std::fmin(h.note_age * 3, (5 - h.note_age) * 1.4f)));
}

// The Home companion's mark, bottom right: a hollow dim ring for the built-in lines, a soft dot while an AI is
// connected, a ring round it while it is answering. Its name shows for a few seconds after a change.
void draw_ai(const Page& p, const QuestUi& u, ULONGLONG now) {
    if (!u.ai_show || u.scene || u.ai == 0) return;          // nothing runs: nothing is drawn
    const float x = 1920 - 46.f, y = 1080 - 44.f, r = 6.5f;
    const float age = u.ai_ms && now >= u.ai_ms ? float(now - u.ai_ms) : 1e9f;
    const float label = u.ai_show > 1 && age < 6000 ? std::fmin(1.f, (6000 - age) / 900.f) : 0;
    if (u.ai == 1) look::frame(p, x - r, y - r, 2 * r, 2 * r, look::Soft, .5f, r, 1.6f);
    else {
        look::box(p, x - 2.1f * r, y - 2.1f * r, 4.2f * r, 4.2f * r, look::Mint, u.ai == 3 ? .27f : .13f, 2.1f * r);
        look::box(p, x - r, y - r, 2 * r, 2 * r, look::Mint, u.ai == 3 ? .92f : .6f, r);
        if (u.ai == 3) look::frame(p, x - 1.75f * r, y - 1.75f * r, 3.5f * r, 3.5f * r, look::Mint, .82f, 1.75f * r, 1.8f);
    }
    if (u.ai_line && u.ambient[0]) look::box(p, x - 3.6f * r, y - .45f * r, .9f * r, .9f * r, look::Gold, .86f, .45f * r);   // this line is the AI's
    if (label > 0 && u.ai_label[0]) look::right(p, u.ai_label, x - 3.2f * r - 14, y, look::Small, look::Paper, .8f * label);
}

// Draws one window's part. cw, ch: the client area; at: where this window's picture stands in it. reach: only measures how
// far what is drawn goes (in the client area's pixels), and draws nothing.
bool paint(void* bits, int w, int h, int cw, int ch, POINT at, bool bottom, const QuestUi& u, const hud::Seen& seen, const Anim& a, ULONGLONG now, RectF* reach = nullptr) {
    if (!look::ready()) return false;
    static uint32_t one = 0;
    if (reach) { bits = &one; w = h = 1; }
    memset(bits, 0, static_cast<size_t>(w) * h * 4);
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
    Graphics g(&bmp);
    look::prepare(g);
    Page p = look::page(g, cw, ch, 0, korean(u), u.font);
    p.ox -= float(at.x);
    p.oy -= float(at.y);
    p.reach = reach;
    if (bottom) { draw_bottom(p, u, seen, a, now); draw_ai(p, u, now); }
    else draw_top(p, u, seen, a);
    g.Flush(Gdiplus::FlushIntentionSync);
    return true;
}

float impact_alpha(const QuestUi& u, ULONGLONG now) {
    if (!u.impact_ms || now<u.impact_ms || now-u.impact_ms>=2300) return 0;
    return std::fmin(1.f,(2300-float(now-u.impact_ms))/520.f);
}

float note_alpha(const QuestUi& u, ULONGLONG now) {
    if (!u.note[0] || !u.note_ms || now < u.note_ms) return 0;
    const double t = static_cast<double>(now - u.note_ms);
    if (t < 350) return static_cast<float>(t / 350);
    if (t < 4600) return 1;
    if (t < 5300) return static_cast<float>(1 - (t - 4600) / 700);
    return 0;
}

// ------------------------------------------------------------------------------------------------- the windows

struct Win {
    HWND wnd = nullptr;
    HDC mem = nullptr;
    HBITMAP bmp = nullptr;
    void* bits = nullptr;
    int w = 0, h = 0;
    bool visible = false;
    RECT client = {};
    uint64_t key = 0;     // what the last picture showed
};
Win g_top, g_bottom;
HWND g_fade = nullptr;
bool g_fade_shown = false;
RECT g_fade_rect = {};
int g_fade_alpha = -1;
Anim g_anim;
ULONGLONG g_last = 0;
HWND g_game = nullptr;
ULONGLONG g_game_ms = 0;
bool g_logged = false;

bool surface(Win& W, int w, int h) {
    if (W.bmp && W.w == w && W.h == h) return true;
    if (!W.mem) W.mem = CreateCompatibleDC(nullptr);
    if (W.bmp) DeleteObject(W.bmp);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    W.bits = nullptr;
    W.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &W.bits, nullptr, 0);
    if (!W.bmp || !W.bits) {
        W.bmp = nullptr;
        W.w = W.h = 0;
        return false;
    }
    SelectObject(W.mem, W.bmp);
    W.w = w;
    W.h = h;
    W.key = 0;
    return true;
}

void hide(Win& W) {
    if (!W.visible) return;
    ShowWindow(W.wnd, SW_HIDE);
    W.visible = false;
    W.key = 0;
}

// How large the window has to be, in the client area.
RECT needs(int cw, int ch, bool bottom, const QuestUi& u, const hud::Seen& seen, const Anim& a, ULONGLONG now) {
    RectF reach;
    if (!paint(nullptr, 1, 1, cw, ch, POINT{0, 0}, bottom, u, seen, a, now, &reach) || reach.Width <= 0) return {};
    return {(std::max)(0, int(std::floor(reach.X)) - 2), (std::max)(0, int(std::floor(reach.Y)) - 2),
            (std::min)(cw, int(std::ceil(reach.GetRight())) + 2), (std::min)(ch, int(std::ceil(reach.GetBottom())) + 2)};
}

void show(Win& W, POINT o, bool bottom, const QuestUi& u, const hud::Seen& seen, uint64_t key, ULONGLONG now, int cw, int ch) {
    const RECT client{o.x, o.y, o.x + cw, o.y + ch};
    if (W.visible && key == W.key && EqualRect(&client, &W.client)) return;
    W.key = key;
    W.client = client;
    const RECT r = needs(cw, ch, bottom, u, seen, g_anim, now);
    const int x0 = r.left, y0 = r.top, w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) { hide(W); return; }
    if (!surface(W, w, h)) return;
    W.key = key;
    if (!paint(W.bits, W.w, W.h, cw, ch, POINT{x0, y0}, bottom, u, seen, g_anim, now)) return;
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    POINT pos{o.x + x0, o.y + y0};
    SIZE sz{W.w, W.h};
    POINT src{0, 0};
    HDC scr = GetDC(nullptr);
    UpdateLayeredWindow(W.wnd, scr, &pos, &sz, W.mem, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(nullptr, scr);
    if (!W.visible) {
        SetWindowPos(W.wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        W.visible = true;
    }
}

float step(float v, bool up, double dt, double ms) {
    v += static_cast<float>((up ? dt : -dt) / ms);
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }

void tick() {
    QuestUi u;
    quest_ui_read(&u);
    const ULONGLONG now = GetTickCount64();
    const hud::Seen seen = hud::seen(now);
    hud::lasting(!seen.clock.empty() || watched(u));
    const double dt = g_last ? static_cast<double>(now - g_last) : 0.0;
    g_last = now;
    {   // a quest's note that came while she was reading: it is shown when she looks up
        static std::wstring label, words;
        static ULONGLONG since = 0;
        if (u.note[0] && note_alpha(u, now) > 0) {
            if (seen.reads) { label = u.quest; words = u.note; since = 0; }
            else words.clear();
        } else if (!words.empty() && !seen.reads && !u.scene && !u.box) {
            if (!since) since = now;
            wcsncpy_s(u.quest, label.c_str(), _TRUNCATE);
            wcsncpy_s(u.note, words.c_str(), _TRUNCATE);
            u.note_ms = since;
            if (note_alpha(u, now) <= 0 && now > since + 1000) words.clear();
        }
    }
    g_anim.bars = step(g_anim.bars, u.scene || u.bicycle, dt, 420);
    g_anim.box = step(g_anim.box, u.box && now + 150 >= u.line_ms, dt, 200);   // after the camera has come in
    g_anim.prompt = step(g_anim.prompt, u.prompt[0] && !u.box && !u.scene, dt, 180);
    g_anim.note = note_alpha(u, now);
    g_anim.impact = impact_alpha(u, now);
    if (!g_game || now - g_game_ms > 1000) {
        g_game = game_window();
        g_game_ms = now;
    }
    const bool can = g_game && game_focused() && (game_in_level() || other_game()) && !capture_mode() && !menu_is_open() && !map_is_open() &&
                     !wheel_is_open() && !hud::is_film(now);
    RECT cr{};
    POINT o{0, 0};
    if (can && GetClientRect(g_game, &cr) && ClientToScreen(g_game, &o) && cr.right > 0 && cr.bottom > 0) {
        const int cw = cr.right, ch = cr.bottom;
        const int shown = quest_ui_shown(u, now);
        // what the pictures show: redrawn when any of it changes
        const uint64_t both = mix(mix(mix(u.serial, seen.of), static_cast<uint64_t>(keys::device())), static_cast<uint64_t>(g_anim.bars * 1000));
        const uint64_t kb = mix(mix(mix(both, static_cast<uint64_t>(g_anim.box * 1000)), static_cast<uint64_t>(g_anim.prompt * 1000)),
                                static_cast<uint64_t>(shown) + (now >= u.line_ms ? 7777 : 0) + static_cast<uint64_t>(seen.said.done * 200) * 100000 +
                                    (u.ai && u.ai_show > 1 && now - u.ai_ms < 6300 ? (now - u.ai_ms) / 90 * 10000000 : 0));      // the companion's name goes by the clock
        const uint64_t kt = mix(mix(mix(both, static_cast<uint64_t>(g_anim.note * 1000)), static_cast<uint64_t>(g_anim.impact * 1000)),
                                static_cast<uint64_t>(u.skip_hold * 1000) + static_cast<uint64_t>(seen.note.empty() ? 0 : seen.note_age * 60) * 10000);
        const bool want_bottom = u.street[0] || u.town.mode || u.heard[0].serial || u.ambient[0] || g_anim.bars > 0 || (g_anim.box > 0 && u.text[0]) || (g_anim.prompt > 0 && u.prompt[0]) ||
                                 seen.speaks || seen.has_panel || !seen.keys.empty() || (u.ai && u.ai_show);
        const bool want_top = g_anim.bars > 0 || g_anim.note > 0 || g_anim.impact > 0 || u.skip_hold > 0.0f || !seen.note.empty() || !seen.clock.empty() || watched(u);
        const bool list = !u.scene && !u.box && (seen.has_panel || u.town.mode == 2 || (u.town.mode == 4 && u.town.choices));
        if (list) {                                  // the mouse on it
            static int on = -1;
            hud::Hand h;
            float x = 0, y = 0;
            pointer_lend();
            const bool out = pointer_take(&x, &y, &h.clicks, &h.backs, &h.notches);
            if (out) h.row = quest_ui_row_at(x, y);
            h.moved = h.row != on && h.row >= 0;
            on = h.row;
            hud::hand_on(h);
        } else g_rows.clear();
        if (want_bottom) show(g_bottom, o, true, u, seen, kb | 1, now, cw, ch);
        else hide(g_bottom);
        if (want_top) show(g_top, o, false, u, seen, kt | 1, now, cw, ch);
        else hide(g_top);
        if (!g_logged && (want_bottom || want_top)) {
            g_logged = true;
            log("quest: overlay shown over a %dx%d client area", cw, ch);
        }
    } else {
        hide(g_bottom);
        hide(g_top);
    }
    // the fade: black over the client area, under the dialogue windows
    const float fa = quest_ui_fade(u, now);
    if (can && fa > 0.002f && cr.right > 0 && cr.bottom > 0) {
        const RECT r{o.x, o.y, o.x + cr.right, o.y + cr.bottom};
        const int alpha = static_cast<int>(fa * 255.0f + 0.5f);
        if (alpha != g_fade_alpha) {
            SetLayeredWindowAttributes(g_fade, 0, static_cast<BYTE>(alpha > 255 ? 255 : alpha), LWA_ALPHA);
            g_fade_alpha = alpha;
        }
        if (!g_fade_shown || !EqualRect(&r, &g_fade_rect)) {
            SetWindowPos(g_fade, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
            g_fade_rect = r;
            g_fade_shown = true;
            for (Win* w : {&g_bottom, &g_top})   // the dialogue stays on top of the black
                if (w->visible) SetWindowPos(w->wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    } else if (g_fade_shown) {
        ShowWindow(g_fade, SW_HIDE);
        g_fade_shown = false;
    }
}

LRESULT CALLBACK fade_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_ERASEBKGND: {
            RECT r;
            GetClientRect(h, &r);
            FillRect(reinterpret_cast<HDC>(w), &r, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            FillRect(dc, &ps.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_TIMER: shortage::spare(shortage::Pages, tick); return 0;
        case WM_PAINT: ValidateRect(h, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CLOSE: overlay_close_to_game(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

DWORD WINAPI ui_thread(LPVOID) {
    HINSTANCE hi = reinterpret_cast<HINSTANCE>(&__ImageBase);
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = hi;
    wc.lpszClassName = L"TrrQuest";
    if (!RegisterClassW(&wc)) {
        log("quest: RegisterClass failed (%lu)", GetLastError());
        return 1;
    }
    const DWORD ex = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    g_top.wnd = CreateWindowExW(ex, L"TrrQuest", L"TRR dialogue", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    g_bottom.wnd = CreateWindowExW(ex, L"TrrQuest", L"TRR dialogue", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    WNDCLASSW fc{};
    fc.lpfnWndProc = fade_proc;
    fc.hInstance = hi;
    fc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    fc.lpszClassName = L"TrrQuestFade";
    RegisterClassW(&fc);
    g_fade = CreateWindowExW(ex, L"TrrQuestFade", L"TRR fade", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    if (g_fade) SetLayeredWindowAttributes(g_fade, 0, 0, LWA_ALPHA);
    if (!g_top.wnd || !g_bottom.wnd || !g_fade) {
        log("quest: overlay windows failed (%lu)", GetLastError());
        return 1;
    }
    SetTimer(g_bottom.wnd, 1, 15, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

}  // namespace

void quest_ui_publish(const QuestUi& u) {
    const shortage::Hold hold(g_lock);
    g_shared = u;
}

void quest_ui_read(QuestUi* u) {
    const shortage::Hold hold(g_lock, true);
    *u = g_shared;
}

static float fade_alone(const QuestUi& u, ULONGLONG now) {
    if (u.fade_len <= 0 || now >= u.fade_ms + static_cast<ULONGLONG>(u.fade_len)) return u.fade_to;
    if (now <= u.fade_ms) return u.fade_from;
    const float t = static_cast<float>(now - u.fade_ms) / static_cast<float>(u.fade_len);
    return u.fade_from + (u.fade_to - u.fade_from) * t;
}
float quest_ui_fade(const QuestUi& u, ULONGLONG now) {
    const float f = fade_alone(u, now);
    if (!u.blink_ms || now < u.blink_ms || now >= u.blink_ms + BLINK_OVER) return f;
    const float t = static_cast<float>(now - u.blink_ms);
    return (std::max)(f, t < BLINK_DARK ? t / BLINK_DARK : t <= BLINK_LIGHTER ? 1.0f : (BLINK_OVER - t) / (BLINK_OVER - BLINK_LIGHTER));
}

// The typewriter: a character a step, a little pause after a full stop or a comma.
int quest_ui_shown(const QuestUi& u, ULONGLONG now) {
    const int n = static_cast<int>(wcslen(u.text));
    if (u.complete || u.cps <= 0) return n;
    if (now < u.line_ms) return 0;
    double budget = static_cast<double>(now - u.line_ms) * u.cps / 1000.0;
    for (int i = 0; i < n; ++i) {
        const wchar_t ch = u.text[i];
        double cost = 1.0;
        if (i + 1 < n && (u.text[i + 1] == L' ' || u.text[i + 1] == L'\n')) {
            if (ch == L'.' || ch == L'!' || ch == L'?') cost = 7.0;
            else if (ch == L',' || ch == L';' || ch == L':' || ch == 0x2014) cost = 3.5;
        }
        if (budget < cost) return i;
        budget -= cost;
    }
    return n;
}

void quest_ui_start() {
    static bool started = false;
    if (started) return;
    started = true;
    HANDLE t = CreateThread(nullptr, 0, ui_thread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

int quest_ui_row_at(float x, float y) {
    for (size_t i = 0; i < g_rows.size(); ++i) if (g_rows[i].Contains(x, y)) return int(i);
    return -1;
}

static Anim settled(const QuestUi& u, ULONGLONG now) {
    Anim a;
    a.bars = (u.scene || u.bicycle) ? 1.0f : 0.0f;
    a.box = u.box ? 1.0f : 0.0f;
    a.prompt = u.prompt[0] && !u.box && !u.scene ? 1.0f : 0.0f;
    a.note = note_alpha(u, now);
    a.impact = impact_alpha(u, now);
    return a;
}

bool quest_ui_window_test(const QuestUi& u, ULONGLONG now, int w, int h, bool bottom, RECT* at, std::vector<uint32_t>* picture) {
    const Anim a = settled(u, now);
    const hud::Seen seen = hud::seen(hud::clock_ms());
    *at = needs(w, h, bottom, u, seen, a, now);
    const int pw = at->right - at->left, ph = at->bottom - at->top;
    picture->assign(static_cast<size_t>(pw) * ph, 0);
    return pw <= 0 || ph <= 0 || paint(picture->data(), pw, ph, w, h, POINT{at->left, at->top}, bottom, u, seen, a, now);
}

bool quest_ui_render_test(const QuestUi& u, ULONGLONG now, void* bits, int w, int h) {
    const Anim a = settled(u, now);
    const hud::Seen seen = hud::seen(hud::clock_ms());
    std::vector<uint32_t> part(static_cast<size_t>(w) * h);
    if (!paint(bits, w, h, w, h, POINT{0, 0}, true, u, seen, a, now)) return false;
    if (!paint(part.data(), w, h, w, h, POINT{0, 0}, false, u, seen, a, now)) return false;
    uint32_t* out = static_cast<uint32_t*>(bits);
    for (size_t i = 0; i < part.size(); ++i) {   // the top part over the bottom one (premultiplied "over")
        const uint32_t s = part[i];
        const uint32_t sa = s >> 24;
        if (!sa) continue;
        const uint32_t d = out[i];
        uint32_t r = 0;
        for (int sh = 0; sh < 32; sh += 8) {
            const uint32_t sc = (s >> sh) & 0xFF, dc = (d >> sh) & 0xFF;
            r |= ((sc + dc * (255 - sa) / 255) & 0xFF) << sh;
        }
        out[i] = r;
    }
    return true;
}

}  // namespace trmod
