// Rooms drawn together (room_visibility.h Link), included by proxy.cpp.
//
// 0xE030 (camera room) starts the frame's draw list, 0xDED0 walks the portals from there. When it returns the list is
// complete, phd_mxptr stands on the view matrix again and nothing is drawn yet: owners are added here. The list is
// int16[200] at 0x420AA0 with its length at 0x420C34; the room count follows it at 0x420C30, so a longer list would
// write over that (DRAW_LIST_MAX).
namespace {
constexpr uint32_t RVA_DRAW_ROOMS = 0xE030, RVA_DRAW_LIST = 0x420AA0, RVA_DRAW_COUNT = 0x420C34;
constexpr uint32_t RVA_W2V_X = 0x2CB92C, RVA_W2V_Y = 0x2CB93C, RVA_W2V_Z = 0x2CB94C;
constexpr uint32_t RVA_PERSP = 0x2CB950, RVA_CENTER_X = 0x2CB904, RVA_CENTER_Y = 0x2CB908;
constexpr uint32_t RVA_PICTURE_W = 0x2CB8E4, RVA_PICTURE_H = 0x2CB8E0;   // int16
constexpr double LINK_REACH = 40.0;   // blocks: further off the exterior pass (home_distance.inl) stands in
constexpr double OPEN_REACH = 40.0;
constexpr double TOWN_REACH = 24.0;   // from open ground, the edge of the town as well
constexpr int FIRST_OUTDOORS = 32;    // the rooms before it are the manor's own, windows and all

// Open ground: the manor's garden, the old estate, the quays, the lay-by and the A37 with the fields around them.
// There the way to a field that fills half the picture may lead through a gate or a room behind the camera, so the
// portals dropped and found it again with every turn of the wheel, and the flat land behind everything
// (home_land.inl) stood in for it meanwhile. These are drawn whenever they are near and in the picture. The streets
// (105 to 171) stay with their portals: the houses close every view the portals do. The west end (101 to 104) shows
// its backs to the fields.
constexpr bool open_ground(int r) {
    return (r >= 32 && r <= 50) || (r >= 76 && r <= 96) || (r >= 101 && r <= 104) || (r >= 128 && r <= 131) ||
           (r >= 136 && r <= 140) || (r >= 172 && r <= 252);
}

// Westborough, by the room numbers of route_manor.py and downland.py (checked against the level in home_links_fit).
const rooms::Link kHomeLinks[] = {
    // the headland and its cove: rooms 88 and 89 are the ground, 181 to 184 the bay, its trees and its rocks
    {89, {88, 181, 183, 184, -1}, {148, 178, 65, 97}},
    {88, {89, 181, 183, 184, -1}, {132, 150, 75, 97}},
    {181, {88, 89, 184, -1}, {129, 161, 80, 112}},
    {184, {88, 89, 181, 183, -1}, {147, 179, 67, 129}},
    // the lawn beyond the ha-ha: the manor's grounds and the avenue look onto the high street's rooms
    {119, {35, 36, 37, 104, 120, 121, -1}, {2, 51, 66, 81}},
    {120, {37, 104, 119, -1}, {11, 35, 78, 104}},
    {121, {35, 36, 119, 122, -1}, {34, 57, 67, 81}},
    {122, {34, 35, 121, -1}, {55, 71, 67, 81}},
    {199, {82, 123, -1}, {86, 93, 75, 81}},
    {79, {34, -1}, {70, 72, 56, 61}},
    // the parapets of the two bridges
    {130, {129, -1}, {55, 57, 130, 151}},
    {139, {138, -1}, {165, 167, 130, 151}},
    // the west end's street floor, seen from the avenue
    {103, {120, -1}, {1, 20, 49, 58}},
    {104, {120, -1}, {1, 20, 57, 68}},
    // the northern cliffs, the green under the church
    {87, {86, 91, -1}, {131, 150, 34, 77}},
    {82, {180, -1}, {98, 106, 76, 84}},
};

bool home_links_fit() {
    static const struct { int16_t room; int32_t x, z; } at[] = {{89, 148, 65}, {181, 129, 91}, {120, 11, 79}, {104, 0, 52}};
    const int16_t n = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    uint8_t* const r = tr1::rooms();
    if (!r || n < 200) return false;
    for (const auto& a : at) {
        const uint8_t* p = r + ptrdiff_t(a.room) * tr1::ROOM_STRIDE;
        if (*reinterpret_cast<const int32_t*>(p + tr1::ROOM_X) != a.x * 1024 ||
            *reinterpret_cast<const int32_t*>(p + tr1::ROOM_Z) != a.z * 1024) return false;
    }
    return true;
}

template <class T> T game_at(uint32_t rva) { return *reinterpret_cast<const T*>(g_base + rva); }

using DrawRoomsFn = void (*)(int room);
DrawRoomsFn g_orig_draw_rooms = nullptr;

void draw_rooms_hook(int room) {
    g_orig_draw_rooms(room);
    const int mode = testctl::room_mode().load(std::memory_order_relaxed);
    if (!home_links_fit()) return;
    int32_t& count = *reinterpret_cast<int32_t*>(g_base + RVA_DRAW_COUNT);
    int16_t* const list = reinterpret_cast<int16_t*>(g_base + RVA_DRAW_LIST);
    uint8_t* const all = tr1::rooms();
    auto at = [all](int i) { return all + ptrdiff_t(i) * tr1::ROOM_STRIDE; };
    rooms::Eye eye;
    const int32_t* m = *reinterpret_cast<const int32_t* const*>(g_base + tr1::RVA_PHD_MXPTR);
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) eye.row[i][k] = m[i * 4 + k] / 16384.0;
    eye.at[0] = game_at<int32_t>(RVA_W2V_X);
    eye.at[1] = game_at<int32_t>(RVA_W2V_Y);
    eye.at[2] = game_at<int32_t>(RVA_W2V_Z);
    eye.lens = game_at<int32_t>(RVA_PERSP);
    eye.cx = game_at<int32_t>(RVA_CENTER_X);
    eye.cy = game_at<int32_t>(RVA_CENTER_Y);
    eye.w = game_at<int16_t>(RVA_PICTURE_W);
    eye.h = game_at<int16_t>(RVA_PICTURE_H);
    auto add = [&](int i) {
        uint8_t* const r = at(i);
        if (r[tr1::ROOM_BOUND_ACTIVE] || count >= DRAW_LIST_MAX) return;
        r[tr1::ROOM_BOUND_ACTIVE] = 1;
        *reinterpret_cast<int16_t*>(r + tr1::ROOM_BOUND_LEFT) = 0;
        *reinterpret_cast<int16_t*>(r + tr1::ROOM_BOUND_TOP) = 0;
        *reinterpret_cast<int16_t*>(r + tr1::ROOM_BOUND_RIGHT) = game_at<int16_t>(RVA_PICTURE_W);
        *reinterpret_cast<int16_t*>(r + tr1::ROOM_BOUND_BOTTOM) = game_at<int16_t>(RVA_PICTURE_H);
        list[count++] = static_cast<int16_t>(i);
    };
    const int native = count;
    const int rooms_n = game_at<int16_t>(tr1::RVA_ROOM_COUNT);
    // Each outdoor room within reach blocks of the camera, as far as it is in the picture.
    auto near_rooms = [&](double reach, bool open) {
        for (int i = FIRST_OUTDOORS; i < rooms_n; ++i) {
            if (open && !open_ground(i)) continue;
            const uint8_t* r = at(i);
            if (r[tr1::ROOM_BOUND_ACTIVE] || !(*reinterpret_cast<const uint16_t*>(r + tr1::ROOM_FLAGS) & 0x100)) continue;
            const int32_t x = *reinterpret_cast<const int32_t*>(r + tr1::ROOM_X), z = *reinterpret_cast<const int32_t*>(r + tr1::ROOM_Z);
            rooms::Box b;
            if (!rooms::extents().box(i, x, z, b))
                b = {x / 1024.f - 6, x / 1024.f + *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX) + 6, z / 1024.f - 6,
                     z / 1024.f + *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ) + 6, -32.f, 8.f};
            // (half a block more: relief and wind move things about)
            const rooms::Box all{b.x0 - .5f, b.x1 + .5f, b.z0 - .5f, b.z1 + .5f, b.y0 - 1.f, b.y1 + .5f};
            if (rooms::away(b, eye) < reach && rooms::in_view(all, eye)) add(i);
        }
    };
    for (const auto& l : kHomeLinks) {
        if (mode < 0) break;
        bool used = false;
        for (int16_t u : l.users) {
            if (u < 0) break;
            used = used || at(u)[tr1::ROOM_BOUND_ACTIVE] != 0;
        }
        if (used && rooms::away(l.where, eye) < LINK_REACH && rooms::in_view(l.where, eye)) add(l.owner);
    }
    // From a room under the open sky only: indoors the windows are portals, and the manor's walls stand in the garden.
    if (mode >= 0 && room >= FIRST_OUTDOORS && room < rooms_n &&
        (*reinterpret_cast<const uint16_t*>(at(room) + tr1::ROOM_FLAGS) & 0x100)) {
        near_rooms(OPEN_REACH, true);
        if (open_ground(room)) near_rooms(TOWN_REACH, false);
    }
    const int linked = count;
    if (mode > 0) near_rooms(mode, false);   // the test channel's "rooms near": what should have been there
    if (testctl::room_list().exchange(false)) {
        std::string s;
        for (int i = 0; i < count; ++i) s += (i == native ? " +" : i == linked ? " *" : " ") + std::to_string(list[i]);
        log("rooms: %d by portals, %d added, %d in all:%s", native, linked - native, count, s.c_str());
    }
}

void room_links() {
    static const uint8_t expect[] = {0x48, 0x63, 0xC1, 0x48, 0x69, 0xD0, 0xA8, 0x00, 0x00, 0x00, 0x33, 0xC0};
    void* orig = nullptr;
    if (install_entry_hook(g_base + RVA_DRAW_ROOMS, expect, sizeof(expect), 10,
                           reinterpret_cast<void*>(&draw_rooms_hook), &orig)) {
        g_orig_draw_rooms = reinterpret_cast<DrawRoomsFn>(orig);
        log("rooms: the draw list +0x%X hooked (%d linked stretches at home, at most %d rooms a frame)", RVA_DRAW_ROOMS,
            int(sizeof(kHomeLinks) / sizeof(kHomeLinks[0])), DRAW_LIST_MAX);
    }
}
}  // namespace
