// A night at the station. Part of city_mind_play.cpp.
//
// The caution has been spoken in the street and she has stood still for it. It goes black, a line or two, and she is in the cell
// (city_rooms_care.h, if that house is there: the evening is played in it) or, without it, it is eight in the morning and she stands
// before the door with her pistols in a paper bag. Nobody lays hands on her, and nothing is lost: only a night.
namespace {
enum Scene : uint8_t { NoScene, Darkens, Words, Cell, Darkens2, Morning, Lightens, Walks };
struct {
    Scene at = NoScene;
    double since = 0;
    uint32_t seed = 0;
    bool cell = false, held = false;
} night;
struct { float dark = 0; double when = 0; } curtain;         // under `gate`: the render thread draws it. when: whoever does not hold it up any more has let it go
std::wstring on_black;                                      // what is said meanwhile
constexpr float kBlack = .7f;

// She stands there, looking that way, and the picture with her; level coordinates.
void put_her(int x, int y, int z, int room, float yaw) {
    uint8_t* const lara = tr1::lara_item();
    uint8_t* const items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    if (!lara || !items) return;
    if (at<int16_t>(lara, tr1::ITEM_ROOM) != room) reinterpret_cast<void (*)(int16_t, int16_t)>(g_base + tr1::RVA_ITEM_NEW_ROOM)(int16_t((lara - items) / 0xE50), int16_t(room));
    at<int32_t>(lara, tr1::ITEM_POS_X) = x; at<int32_t>(lara, tr1::ITEM_POS_Y) = y; at<int32_t>(lara, tr1::ITEM_POS_Z) = z;
    at<int16_t>(lara, tr1::ITEM_ROT_Y) = int16_t(uint16_t(int(yaw / 6.2831853f * 65536.f) & 0xFFFF));
    int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    view[0] = view[1] = at<int16_t>(lara, tr1::ITEM_ROT_Y);
    const int32_t c[3] = {x, y - 700, z}, t_[3] = {x, y - 500, z};
    uint8_t* const cam = g_base + tr1::RVA_CAMERA_POS_X;
    uint8_t* const tgt = g_base + tr1::RVA_CAMERA_TARGET_X;
    std::memcpy(cam, c, 12); at<int16_t>(cam, 12) = int16_t(room);
    std::memcpy(tgt, t_, 12); at<int16_t>(tgt, 12) = int16_t(room);
}
void before_the_station() {                                 // on the pavement before its door, her back to it
    const auto& places = t.world.net->places;
    int best = -1;
    for (int i = 0; i < t.world.book->citizens() && best < 0; ++i) {
        const char* const look = t.world.book->look(uint32_t(i), true);
        if (!std::strcmp(look, "police") || !std::strcmp(look, "policewoman")) best = t.folk->works_at(uint32_t(i));
    }
    if (best < 0 || uint32_t(best) >= places.n || !tr1::lara_item()) return;
    const auto& p = places[size_t(best)];
    const float yaw = p.yaw * (6.2831853f / 65536);
    float x = p.x, z = p.z;
    for (float d = 1.1f; d < 2.4f; d += .3f) {              // whichever way the door looks: out on the pavement, not on the road
        for (const float turn : {0.f, 3.1415927f}) {
            const float u = p.x + std::sin(yaw + turn) * d * kM, v = p.z + std::cos(yaw + turn) * d * kM;
            const int l = t.world.net->lies(u, v);
            if (l >= 0 && !(l & (8 | 16))) { x = u; z = v; }
        }
    }
    const int room = at<int16_t>(tr1::lara_item(), tr1::ITEM_ROOM);
    put_her(int(x) + city::kX * 1024, int(2560 - t.world.net->height(x, z)) - 8, int(z) + city::kZ * 1024, room, yaw);
}
void empty_hands() { if (uint8_t* const info = tr1::lara_info()) if (at<int16_t>(info, tr1::INFO_GUN_STATUS) == 4 || at<int16_t>(info, tr1::INFO_GUN_STATUS) == 2) at<int16_t>(info, tr1::INFO_GUN_STATUS) = 3; }
void curtain_to(float dark, const wchar_t* a = nullptr, const wchar_t* b = nullptr) {
    const std::lock_guard<std::mutex> hold(gate);
    curtain.dark = (std::max)(0.f, (std::min)(1.f, dark));
    curtain.when = seconds();
    if (a) on_black = a;
    if (b && *b) (on_black += L" ") += b;
}
void go(Scene s) { night.at = s; night.since = t.now.seconds; }
void hold_her(bool on) { if (on != night.held) input_gate_set(GATE_LAW, night.held = on); }
void night_over() { hold_her(false); night = {}; curtain_to(0, L"", L""); }         // another save, another level: no scene goes on there
// What the two houses are told and what they tell: the fine she may pay at the counter, who lies in the visitors' bed, and that she has sat with him.
void the_houses() {
#ifdef MINDS_CELL
    if (int(t.now.seconds * 30) % 30) return;
    std::wstring en, ko;
    static uint32_t in_bed = minds::kNobody;
    if (const int pounds = watch::fine(en, ko)) city::care::fine(pounds, en, ko);
    if (city::care::fine_paid()) watch::fine_paid();
    uint32_t deed = 0, visited = 0;
    const uint32_t who = minds::laid_up_now(t.now.minute, deed);
    if (who != in_bed) {
        in_bed = who;
        if (who == minds::kNobody) city::care::patient(~0u, L"", L"", L"");
        else city::care::patient(who, t.world.book->name(who, quest_in_korean()), minds::deed_words(deed, 0, false), minds::deed_words(deed, 0, true));
    }
    if (city::care::visited(visited) && visited == in_bed) does(minds::Help, minds::as_who(visited), t.now.x, t.now.z);
#endif
}
// Control thread, every step. True: the stage is taken, and she stands still.
bool night_step() {
    const double in = t.now.seconds - night.since;
    if (night.at != NoScene) { const std::lock_guard<std::mutex> hold(gate); curtain.when = seconds(); }
    if (!on_black.empty()) hud::say(hud::Radio, {L"", on_black, 1, 0});
    const bool ko = quest_in_korean();
    switch (night.at) {
    case NoScene: {
        watch::Arrest a;
        uint8_t* const lara = tr1::lara_item();
#ifdef MINDS_KEY
        if (quest_carrying()) { watch::lets_go(); return false; }
#endif
        if (!lara || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) { watch::lets_go(); return false; }
        if (!watch::arrest(a) || t.now.busy || t.now.riding) return false;                  // when she has finished what she is at
        night.seed = uint32_t(t.now.minute) * 31u + a.officer;
        curtain_to(0, L"", L"");
        go(Darkens);
        return true;
    }
    case Darkens:
        curtain_to(float(in) / kBlack);
        empty_hands();
        if (in < kBlack + .2) return true;
#ifdef MINDS_CELL
        {
            float at_[3], yaw = 0;
            night.cell = city::care::ready() && city::rooms_mark("police_desk", "pd_cell", at_, yaw);
            if (night.cell) { put_her(int(at_[0]), int(at_[1]), int(at_[2]), at<int16_t>(tr1::lara_item(), tr1::ITEM_ROOM), yaw); city::care::lock_up(); watch::released(); go(Lightens); return true; }
        }
#endif
        curtain_to(1, watch::night_words(0, night.seed, ko), L"");
        go(Words);
        return true;
    case Words:
        if (in < 4.6) return true;
        year::sleep_until(8);
        before_the_station();
        watch::released();
        curtain_to(1, watch::night_words(1, night.seed, ko), watch::night_words(2, night.seed, ko));
        go(Morning);
        return true;
    case Morning:
        if (in < 4.8) return true;
        go(Lightens);
        return true;
    case Lightens:
        curtain_to(1 - float(in) / kBlack, L"", L"");
        if (in >= kBlack) go(night.cell ? Cell : NoScene);
        return in < kBlack;
#ifdef MINDS_CELL
    case Cell:                                              // the room has her; her hands are empty until she has signed
        empty_hands();
        if (city::care::asleep()) { curtain_to(0, L"", L""); go(Darkens2); }
        return false;
    case Darkens2:
        curtain_to(float(in) / kBlack);
        if (in < kBlack + .3) return true;
        if (in < 3.4) { curtain_to(1, watch::night_words(0, night.seed, ko), L""); return true; }
        year::sleep_until(7.83f);
        city::care::morning();
        night.cell = false;
        go(Walks);
        return true;
    case Walks:
        curtain_to(1 - float(in) / kBlack, L"", L"");
        empty_hands();
        if (city::care::returned() || in > 600) go(NoScene);
        return false;
#endif
    default: go(NoScene); return false;
    }
}
}
