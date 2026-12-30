// Journeys: from Kingsmere's quays to where the story's next country begins, and home again (docs/STAGES.md, "Journeys").
// Included from stages.cpp.
//
// A journey ends the level as an end trigger does; next_stage() then names the level that starts. The first time the game's
// own start shows its own film of that journey (LIFT, VISION, CANYON), later the stage starts as she left it, behind its
// own loading picture. The windows, their words and the way home are quests (kingsmere.quest). Who starts a stage from the
// menu sees nothing of all this.
constexpr int QUAY_ROOM = 253;
struct Quay { float x, z; int deg, room = QUAY_ROOM; };                    // blocks in Home; the way she looks, 0 north, 90 east
struct Country { int region; Quay quay; int first = regions::k_regions[region].first, last = regions::k_regions[region].last; };          // where she steps off who never left from there
const Country k_countries[] = {
    {regions::find("greece"), {220.42f, 776.88f, 345}},      // before the ferry terminal's glass front, looking into the town
    {regions::find("egypt"), {291.78f, 714.25f, 90}},       // the customs hall
    {regions::find("island"), {286.14f, 687.51f, 0}},      // the quay by the cranes, where the supply boat's board is
    // Unfinished Business: the game goes on from The Hive to Egypt, and from the Temple of the Cat to its credits
    {regions::find("cat"), {291.78f, 714.25f, 90}},      // (she is asked in the museum, and comes back by ship)
    {regions::find("hive"), {291.78f, 712.7f, 90}},
};
constexpr Quay k_hill = {151.5f, 60.5f, 0, 90};    // Peru lies behind the hill: she comes down its track, to Winston at the gate
const Quay* g_quay = &k_countries[0].quay;

const Country* country_of(int level) {
    for (const Country& c : k_countries)
        if (level >= c.first && level <= c.last) return &c;
    return nullptr;
}
bool plain_game() { return !(global<uint32_t>(RVA_RUN_FLAGS) & 1) && !global<uint8_t>(RVA_NEW_GAME_PLUS); }

// She steps off: before Home's first tick.
void arrive() {
    uint8_t* const it = tr1::lara_item();
    if (!it) return;
    int32_t p[3] = {static_cast<int32_t>(g_quay->x * 1024.0f), 0, static_cast<int32_t>(g_quay->z * 1024.0f)};
    int16_t room = static_cast<int16_t>(g_quay->room), yaw = static_cast<int16_t>(g_quay->deg * 65536 / 360);
    if (g_run.left_room >= 0) p[0] = g_run.left_x, p[2] = g_run.left_z, room = g_run.left_room, yaw = g_run.left_yaw;
    if (room >= global<int16_t>(tr1::RVA_ROOM_COUNT)) return;
    const uint8_t* const rm = tr1::rooms() + room * tr1::ROOM_SIZE;
    p[1] = at<int32_t>(const_cast<uint8_t*>(rm), 0x34) - 128;               // (down from its lowest: the floor there)
    int16_t r = room;
    if (!stand(p[0], p[1], p[2], &r)) {
        log("stages: no ground at %d %d in room %d: she is at home in her usual place", p[0] >> 10, p[2] >> 10, room);
        return;
    }
    uint16_t of = static_cast<uint16_t>(r);
    void* const floor = fn<void* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(p[0], p[1], p[2], &of);
    p[1] = fn<int (*)(void*, int, int, int)>(tr1::RVA_GET_HEIGHT)(floor, p[0], p[1], p[2]);
    if (p[1] == tr1::NO_HEIGHT) return;
    fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>((it - global<uint8_t*>(tr1::RVA_ITEMS_PTR)) / ITEM_STRIDE), static_cast<int16_t>(of));
    memcpy(it + tr1::ITEM_POS_X, p, 12);
    at<int16_t>(it, tr1::ITEM_ROT_Y) = yaw;
    memcpy(it + ITEM_WAS, it + tr1::ITEM_POS_X, 0x12);
    log_her("home by ship:");
}
