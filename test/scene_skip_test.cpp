// Offline test for Hold-Space scene skip: hold timer and debounce/latch rules (SkipHold),
// whole-scene and chain fast-forwarding (skip_chain / final_cue_mark), post-skip input gate
// jump suppression (gate.cpp), and the quiet top-right hold progress hint (quest_ui.cpp).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/quest.h"
#include "../src/quest_logic.h"

#pragma comment(lib, "gdiplus.lib")

namespace trmod {
uint8_t* g_base = nullptr;
namespace gaze { void poll(void*, int16_t, int16_t) {} void rest() {} }      // (the heavier look: gaze_test)
void log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
bool game_focused() { return true; }
bool game_in_level() { return true; }
bool capture_mode() { return false; }
bool menu_is_open() { return false; }
bool map_is_open() { return false; }
void pointer_lend() {}
bool pointer_take(float*, float*, int*, int*, int*) { return false; }
bool wheel_is_open() { return false; }
bool quest_in_korean() { return false; }
HWND game_window() { return nullptr; }
namespace testctl {
uint32_t poll(uint32_t flags, void*) { return flags; }
}  // namespace testctl
}  // namespace trmod

using namespace trmod;
using namespace trmod::quest;

static int g_fail = 0;
#define CHECK(c)                                        \
    do {                                                \
        if (!(c)) {                                     \
            printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_fail;                                   \
        }                                               \
    } while (0)

static void test_skip_hold() {
    printf("skip_hold\n");
    SkipHold h;

    // Short taps never trigger and stay invisible below kShowMs.
    CHECK(!h.step(true, true, 1000) && h.progress == 0.0f);
    CHECK(!h.step(true, true, 1050) && h.progress == 0.0f);
    CHECK(!h.step(true, true, 1110) && h.progress == 0.0f);
    CHECK(!h.step(true, false, 1150) && h.progress == 0.0f);

    // Medium tap (500 ms) shows quiet progress, then cancels cleanly on release.
    CHECK(!h.step(true, true, 2000) && h.progress == 0.0f);
    CHECK(!h.step(true, true, 2500) && h.progress > 0.2f && h.progress < 0.4f);
    CHECK(!h.step(true, false, 2550) && h.progress == 0.0f);

    // Full 1500 ms hold rises monotonically and fires once at kHoldMs.
    CHECK(!h.step(true, true, 3000) && h.progress == 0.0f);
    CHECK(!h.step(true, true, 3400));
    const float p1 = h.progress;
    CHECK(!h.step(true, true, 4000));
    const float p2 = h.progress;
    CHECK(!h.step(true, true, 4499));
    const float p3 = h.progress;
    CHECK(p1 > 0.0f && p2 > p1 && p3 > p2 && p3 < 1.0f);
    CHECK(h.step(true, true, 4500));
    CHECK(h.progress == 0.0f);

    // Keeping Space held after skip (even if a new scene begins) never fires again until release.
    CHECK(!h.step(true, true, 6500));
    CHECK(!h.step(false, true, 6600));
    CHECK(!h.step(true, true, 6700));
    CHECK(!h.step(true, true, 9000));

    // Release clears latch so a fresh hold works.
    CHECK(!h.step(true, false, 9100));
    CHECK(!h.step(true, true, 9200));
    CHECK(h.step(true, true, 10700));

    // Space already held when a scene begins must be ignored until released.
    SkipHold pre;
    CHECK(!pre.step(false, true, 100));
    CHECK(!pre.step(true, true, 200));
    CHECK(!pre.step(true, true, 3000) && pre.progress == 0.0f);
    CHECK(!pre.step(true, false, 3100));
    CHECK(!pre.step(true, true, 3200));
    CHECK(pre.step(true, true, 4700));

    // Losing eligibility (menu open or focus lost) resets the hold and latches until release.
    SkipHold mid;
    CHECK(!mid.step(true, true, 1000));
    CHECK(!mid.step(true, true, 2000) && mid.progress > 0.5f);
    CHECK(!mid.step(false, true, 2100) && mid.progress == 0.0f);
    CHECK(!mid.step(true, true, 4000) && mid.progress == 0.0f);
    CHECK(!mid.step(true, false, 4100));
    CHECK(!mid.step(true, true, 4200));
    CHECK(mid.step(true, true, 5700));
}

struct MockSink {
    std::vector<std::string> seen;
    std::set<std::string> flags;
    std::vector<std::string> stopped_sounds;
    std::vector<std::string> chapters;
    std::vector<std::string> doors;
    std::wstring last_note;
    int outfit = -1;
    bool has_lara = false;
    double lx = 0, lz = 0, lyaw = 0;
    bool has_partner = false;
    std::string partner_id;
    double px = 0, pz = 0, pyaw = 0;
    int skipped_waits = 0, skipped_fades = 0, skipped_anims = 0, skipped_sounds = 0;

    void on_seen(const Talk& t) { seen.push_back(t.id); }
    void on_cue_mark(const Talk& t, bool partner, const Mark& m) {
        if (!partner) {
            has_lara = true;
            lx = m.x;
            lz = m.z;
            lyaw = m.yaw;
        } else {
            has_partner = true;
            partner_id = t.npc;
            px = m.x;
            pz = m.z;
            pyaw = m.yaw;
        }
    }
    void on_action(const Talk&, const Action& a) {
        switch (a.kind) {
            case Action::kWait: ++skipped_waits; break;
            case Action::kFade: ++skipped_fades; break;
            case Action::kAnim: ++skipped_anims; break;
            case Action::kSound: ++skipped_sounds; break;
            case Action::kLook: break;
            case Action::kCue:
            case Action::kStopSound:
                stopped_sounds.push_back(a.arg);
                break;
            case Action::kSet:
                flags.insert(a.arg);
                break;
            case Action::kClear:
                flags.erase(a.arg);
                break;
            case Action::kMove:
            case Action::kWalk:
                if (a.arg == "lara") {
                    has_lara = true;
                    lx = a.x;
                    lz = a.z;
                    if (a.has_deg) lyaw = a.deg;
                } else {
                    has_partner = true;
                    partner_id = a.arg;
                    px = a.x;
                    pz = a.z;
                    if (a.has_deg) pyaw = a.deg;
                }
                break;
            case Action::kTurn:
                if (a.arg == "lara") lyaw = a.deg;
                else pyaw = a.deg;
                break;
            case Action::kOutfit:
                outfit = a.count;
                break;
            case Action::kOpen:
                doors.push_back("open:" + a.arg);
                break;
            case Action::kClose:
                doors.push_back("close:" + a.arg);
                break;
            case Action::kNote:
                last_note = a.text;
                break;
            case Action::kChapter:
                chapters.push_back(a.arg);
                if (a.arg == "briefing" || a.arg == "cafe") flags.insert("briefed");
                break;
            default:
                break;
        }
    }
};

static void test_skip_chain() {
    printf("skip_chain\n");
    const char* src =
        "[quest]\nlevel = 0\n"
        "[npc larson]\nobject = 27\nname = Larson\n"
        "[item wardrobe]\nobject = 57\nnear = 44.5 48.5\n"
        "[talk natla_call]\non = auto\ncamera = portrait\n"
        "cue = 1 4600 -1 poise clear manor_ring\n"
        "mark = 0 42 50.5 90\nmark = 4600 42.44 50.5 90\n"
        "cut = 1 0 4600 world 38 -1900 48 42 -1800 50 to 38 -1900 48 42 -1800 50\n"
        "say = -: ...\n"
        "cue = 11 3170 0 hook clear errand_hook\n"
        "mark = 0 38.02 47.87 180\nmark = 3170 38.02 47.87 180\n"
        "cut = 2 0 3170 world 37 -1900 48 38 -1800 48 to 37 -1900 48 38 -1800 48\n"
        "say = lara: Something waterproof.\n"
        "do = set called\n"
        "do = note Change for town\n"
        "[talk appointment]\non = auto\ncamera = portrait\nnpc = larson\n"
        "cue = 12 4000 -1 poise clear -\n"
        "mark = 0 -4.5 164.83 0\nmark = 4000 -4.54 177.46 0\n"
        "peer = 0 -0.59 171.87 -127\npeer = 4000 -5.35 177.83 117\n"
        "cut = 1 0 4000 world -6 2000 163 -4 2000 166 to -6 2000 163 -4 2000 166\n"
        "say = larson: Right this way.\n"
        "do = play hill_call\n"
        "[talk hill_call]\non = auto\ncamera = portrait\nnpc = larson\n"
        "cue = 21 3000 0 listen video -\n"
        "cut = 1 0 3000 world -5 2000 178 -4 2000 178 to -5 2000 178 -4 2000 178\n"
        "say = -: Miss Croft.\n"
        "do = chapter briefing\n"
        "do = play weighing_up\n"
        "[talk weighing_up]\non = auto\ncamera = portrait\nnpc = larson\n"
        "cue = 37 5000 0 poise clear -\n"
        "mark = 0 -4.45 165.6 180\nmark = 5000 -4.45 164.79 120\n"
        "cut = 1 0 5000 world -4 1900 164 -4 1900 165 to -4 1900 164 -4 1900 165\n"
        "say = lara: Was it always that high?\n"
        "do = note Hire Callum or Geoffrey\n"
        "[talk wardrobe_change]\non = auto\ncamera = none\n"
        "do = walk lara 44.35 48.5 90\n"
        "do = wait lara\n"
        "do = open wardrobe\n"
        "do = wait 1400\n"
        "do = walk lara 45.8 48.5\n"
        "do = wait lara\n"
        "do = fade out 600\n"
        "do = outfit classic\n"
        "do = wait 500\n"
        "do = move lara 45.8 48.5 270\n"
        "do = fade in 600\n"
        "do = walk lara 44.3 48.5\n"
        "do = wait lara\n"
        "do = close wardrobe\n"
        "do = set dressed\n"
        "do = cue chime 5000\n"
        "[talk loop_a]\non = auto\ndo = play loop_b\n"
        "[talk loop_b]\non = auto\ndo = play loop_a\n";

    Script s;
    parse(src, "skip.quest", s, false);
    check(s);
    CHECK(s.problems.empty());

    // 1. Single voiced cutscene (natla_call).
    {
        MockSink sink;
        const int n = skip_chain(s, s.talk_index("natla_call"), 0, true, -1, 0, sink);
        CHECK(n == 1 && sink.seen.size() == 1 && sink.seen[0] == "natla_call");
        CHECK(sink.has_lara && std::fabs(sink.lx - 38.02) < 1e-6 && std::fabs(sink.lz - 47.87) < 1e-6 && sink.lyaw == 180);
        CHECK(sink.flags.count("called") == 1 && sink.last_note == L"Change for town");
    }

    // 2. Chained beat (appointment -> hill_call -> weighing_up): one hold finishes all three.
    {
        MockSink sink;
        const int n = skip_chain(s, s.talk_index("appointment"), 0, true, -1, 0, sink);
        CHECK(n == 3 && sink.seen.size() == 3);
        CHECK(sink.seen[0] == "appointment" && sink.seen[1] == "hill_call" && sink.seen[2] == "weighing_up");
        CHECK(sink.has_partner && sink.partner_id == "larson");
        CHECK(std::fabs(sink.px - (-5.35)) < 1e-6 && std::fabs(sink.pz - 177.83) < 1e-6 && sink.pyaw == 117);
        CHECK(sink.has_lara && std::fabs(sink.lx - (-4.45)) < 1e-6 && std::fabs(sink.lz - 164.79) < 1e-6 && sink.lyaw == 120);
        CHECK(sink.flags.count("briefed") == 1 && sink.chapters.size() == 1 && sink.chapters[0] == "briefing");
        CHECK(sink.last_note == L"Hire Callum or Geoffrey");
    }

    // 3. Skipping mid-runner (wardrobe_change, pc = 6 at `fade out 600`): only remaining actions run.
    {
        MockSink sink;
        const int ti = s.talk_index("wardrobe_change");
        const int n = skip_chain(s, ti, 6, false, -1, 0, sink);
        CHECK(n == 1);
        CHECK(sink.outfit == 1);   // classic
        CHECK(sink.has_lara && std::fabs(sink.lx - 44.3) < 1e-6 && std::fabs(sink.lz - 48.5) < 1e-6 && sink.lyaw == 270);
        CHECK(sink.doors.size() == 1 && sink.doors[0] == "close:wardrobe");   // open was before start_pc
        CHECK(sink.flags.count("dressed") == 1);
        CHECK(sink.skipped_fades == 2 && sink.skipped_waits == 2);
        CHECK(sink.stopped_sounds.size() == 1 && sink.stopped_sounds[0] == "chime");
    }

    // 4. Loop guard caps cyclic `do = play` chains at depth 8 (9 talks max from depth 0).
    {
        MockSink sink;
        const int n = skip_chain(s, s.talk_index("loop_a"), 0, true, -1, 0, sink);
        CHECK(n == 9);
    }
}

static uint32_t g_fake_poll_bits = 0;
static uint32_t __fastcall fake_poll(void*, int) { return g_fake_poll_bits; }

static void test_gate_blocks_held_jump_after_skip() {
    printf("gate_post_skip\n");
    std::vector<uint8_t> fake_base(tr1::RVA_IFACE_PTR + 16, 0);
    std::vector<uint8_t> fake_iface(tr1::IFACE_HOTKEY + 16, 0);
    g_base = fake_base.data();
    uint8_t* iface_ptr = fake_iface.data();
    memcpy(g_base + tr1::RVA_IFACE_PTR, &iface_ptr, sizeof(iface_ptr));
    void* orig = reinterpret_cast<void*>(&fake_poll);
    memcpy(iface_ptr + tr1::IFACE_POLL, &orig, sizeof(orig));

    input_gate_tick();
    void* wrapped = nullptr;
    memcpy(&wrapped, iface_ptr + tr1::IFACE_POLL, sizeof(wrapped));
    using Poll = uint32_t(__fastcall*)(void*, int);
    const Poll poll = reinterpret_cast<Poll>(wrapped);
    CHECK(poll != nullptr && wrapped != orig);

    alignas(8) uint8_t blk[64] = {};
    // Scene active: Space (IN_JUMP) held down to skip does not leak to the game.
    input_gate_set(GATE_DIALOGUE, true);
    g_fake_poll_bits = tr1::IN_JUMP;
    CHECK(poll(blk, 0) == 0);
    CHECK(poll(blk, 0) == 0);

    // Scene skipped while Space is STILL held: Lara must NOT jump until Space is released.
    input_gate_set(GATE_DIALOGUE, false);
    CHECK(poll(blk, 0) == 0);
    CHECK(poll(blk, 0) == 0);

    // Release Space, then press Jump fresh: normal jump works again.
    g_fake_poll_bits = 0;
    CHECK(poll(blk, 0) == 0);
    g_fake_poll_bits = tr1::IN_JUMP;
    CHECK(poll(blk, 0) == tr1::IN_JUMP);

    constexpr uint32_t kFeet = 1;                              // forward
    // A talk in the town she may walk about in: her feet reach the game, nothing else does, and she goes on when it ends.
    g_fake_poll_bits = 0;
    poll(blk, 0);
    input_gate_set(GATE_TOWN, true);
    g_fake_poll_bits = kFeet | tr1::IN_JUMP;
    CHECK(poll(blk, 0) == 0);
    input_gate_pass(15u, true);
    CHECK(poll(blk, 0) == kFeet);
    input_gate_take_shut();
    poll(blk, 0);
    CHECK((input_gate_take_shut() & (kFeet | tr1::IN_JUMP)) == (kFeet | tr1::IN_JUMP));      // the talk still sees both
    input_gate_set(GATE_DIALOGUE, true);
    CHECK(poll(blk, 0) == 0);                                   // something else has come up: she stands
    input_gate_set(GATE_DIALOGUE, false);
    CHECK(poll(blk, 0) == kFeet);
    input_gate_set(GATE_TOWN, false);
    CHECK(poll(blk, 0) == kFeet);                     // the jump key has to be let go first
    g_fake_poll_bits = 0;
    poll(blk, 0);
    input_gate_set(GATE_TOWN, true);
    g_fake_poll_bits = kFeet;
    CHECK(poll(blk, 0) == 0);                                   // and the next talk begins shut
    input_gate_set(GATE_TOWN, false);

    g_base = nullptr;
}

static int count_alpha(const std::vector<uint32_t>& px, int w, int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            n += (px[static_cast<size_t>(y) * w + x] >> 24) != 0;
    return n;
}

static void test_skip_hint_render() {
    printf("skip_hint_render\n");
    const int w = 1280, h = 720;
    std::vector<uint32_t> px(static_cast<size_t>(w) * h);

    QuestUi empty;
    empty.skip_hold = 0.0f;
    CHECK(quest_ui_render_test(empty, 5000, px.data(), w, h));
    CHECK(count_alpha(px, w, w - 340, 0, w, 100) == 0);

    QuestUi mid;
    mid.skip_hold = 0.35f;
    wcscpy_s(mid.skip_label, L"Hold to skip");
    CHECK(quest_ui_render_test(mid, 5000, px.data(), w, h));
    const int lit_mid = count_alpha(px, w, w - 340, 0, w, 100);
    CHECK(lit_mid > 200);

    QuestUi ko;
    ko.skip_hold = 0.90f;
    wcscpy_s(ko.font, L"Malgun Gothic");
    wcscpy_s(ko.skip_label, L"\uae38\uac8c \ub20c\ub7ec \uac74\ub108\ub6f0\uae30");
    CHECK(quest_ui_render_test(ko, 5000, px.data(), w, h));
    const int lit_ko = count_alpha(px, w, w - 340, 0, w, 100);
    CHECK(lit_ko > 200);
}

int main() {
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    test_skip_hold();
    test_skip_chain();
    test_gate_blocks_held_jump_after_skip();
    test_skip_hint_render();
    printf(g_fail ? "scene_skip_test: %d FAILED\n" : "scene_skip_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
