// The house's doors in the game (house_doors.h). Inside quest.cpp, simulation thread only.
//
// They are shut until she is dressed for the town (`door_open`, which also takes the barriers away). The scene in which
// she leaves moves them itself (`door =` in its cues). `study_shut` and `front_shut` keep one of them shut after that:
// the scene lets the front door fall to behind her, and it opens again when she comes back to it, and then stays so.
namespace doorway {
doors::Swing swing[doors::kDoors];
bool fresh = true;
constexpr const char* kShut[doors::kDoors] = {"study_shut", "front_shut"};
constexpr const char* kName[doors::kDoors] = {"study", "front"};

float away(uint8_t* lara, int d) {
    const auto p = street_pose(lara);
    const doors::Door& door = doors::kDoor[d];
    return std::hypot(std::hypot(p.x - door.x, p.z - .5f * (door.z0 + door.z1)), 1.5f * (p.y - doors::kFloor[d]));
}
void tick(uint8_t* lara, const World& w) {
    auto& shown = doors::shown();
    if (g_sess.level != 0 || !lara) { fresh = true; for (int d = 0; d < doors::kDoors; ++d) shown.put(d, 1, 1); return; }
    if (!g_scene.on && !g_run.on && g_flags.count(kShut[doors::kFront]) && away(lara, doors::kFront) < 2.3f * kBlock) {
        g_flags.erase(kShut[doors::kFront]);
        log("quest: she comes back to the front door");
    }
    // What the scene has asked of them up to now: all its cues so far, so that no tick can lose one.
    int asked[doors::kDoors] = {-1, -1}, hands = -1;
    float reach = 0;
    if (g_scene.on && g_scene.talk >= 0) {
        const auto& cues = g_script.talks[size_t(g_scene.talk)].cues;
        const int ms = line_clock(GetTickCount64());
        doors_asked(cues, g_scene.line, ms, asked, doors::kDoors);
        if (size_t(g_scene.line) < cues.size() && cues[size_t(g_scene.line)].push >= 0) {
            hands = cues[size_t(g_scene.line)].push;
            const Stroll walk = stroll(cues, g_scene.line, ms);
            reach = walk.on ? doors::pushed(hands, walk.seconds) : swing[hands].share;
        }
    }
    // Moved at the very moment of a cut: it stands so when the picture comes, and nobody hears it. And what she opens with her
    // hands is shut before.
    static int cut = -1;
    const int now = g_scene.on && g_scene.talk >= 0 ? g_scene.talk * 1000 + g_scene.line : -1;
    if (now != cut && now >= 0 && size_t(g_scene.line) < g_script.talks[size_t(g_scene.talk)].cues.size()) {
        const StageCue& c = g_script.talks[size_t(g_scene.talk)].cues[size_t(g_scene.line)];
        for (const DoorMove& m : c.doors) if (!m.ms) swing[m.which].rest(m.open);
        if (c.push >= 0) swing[c.push].rest(false);
    }
    cut = now;
    for (int d = 0; d < doors::kDoors; ++d) {
        const bool open = asked[d] >= 0 ? asked[d] != 0 : w.flag("door_open") && !g_flags.count(kShut[d]);
        doors::Swing& s = swing[d];
        if (d == hands) {
            if (!s.share && reach > 0) { sound::play(d == doors::kFront ? "front_push" : "study_push"); log("quest: she opens the %s door", kName[d]); }
            s.hold((std::max)(reach, s.share));
            shown.put(d, s.was, s.share);
            continue;
        }
        if (fresh) s.rest(open);
        else if (s.go(open) && (open ? s.share < .1f : s.share > .1f)) {        // (the last inch of what her hands have opened is not heard)
            if (away(lara, d) < 14 * kBlock) sound::play(d == doors::kFront ? open ? "front_open" : "front_shut" : open ? "study_open" : "study_shut");
            log("quest: the %s door %s", kName[d], open ? "opens" : "falls to");
        }
        s.tick(1 / 30.f);
        shown.put(d, s.was, s.share);
    }
    fresh = false;
}
} // namespace doorway

// She does not go to town in what she trains in. The prologue's wardrobe asks for it; whoever is past that story (the doors stand open then)
// changes by herself, in the blink she also has before the mountain: as she sits down in a car, or on foot where the drive meets the road.
// On the grounds she may run about as she likes. `town_wear`: nobody chose it, so for the mountain she changes again (stages.cpp).
// Below nine degrees she takes the jacket.
namespace townwear {
constexpr int kHouse = 2, kTown = 9, kCold = 6;             // for the cold months the jacket with the collar
constexpr float kDrive = 78 * float(kBlock);
ULONGLONG since = 0;
bool refused = false;
void tick(uint8_t* lara, const World& w) {
    const int wears = lara_hd_wears();
    if (wears != kTown && wears != kCold && g_flags.count("town_wear")) g_flags.erase("town_wear");
    if (!since) {
        if (refused || !lara || g_sess.level != 0 || wears != kHouse || !w.flag("door_open") || quest_scene_on()) return;
        if (!veh_rt::is_riding() && !bike_riding() && street_pose(lara).z < kDrive) return;
        since = GetTickCount64();
        quest_blink();
        if (!sound::play("change_clothes")) log("quest: she changes without a sound");
        return;
    }
    if (!quest_is_dark() && GetTickCount64() - since < 150) return;     // (no black to be had: then so)
    since = 0;
    if (g_sess.level != 0 || lara_hd_wears() != kHouse) return;
    const bool cold = year::now().warm < 9;
    refused = !(cold && lara_hd_wear(kCold)) && !lara_hd_wear(kTown);
    if (!refused) g_flags.insert("town_wear");
    log("quest: she changes for the town%s", refused ? ": those clothes are not to be had" : "");
}
} // namespace townwear

// She is somewhere else: at (x, z) blocks and y units, in whatever room that is, looking to `yaw`. Not a step of hers, a
// cut of the scene. False: there is no such place.
bool set_down(uint8_t* lara, double bx, double bz, int y, double yaw) {
    if (!lara || !tr1::rooms()) return false;
    const int x = int(std::lround(bx * kBlock)), z = int(std::lround(bz * kBlock)), rooms_ = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    for (int r = 0; r < rooms_; ++r) {
        const uint8_t* const p = tr1::rooms() + size_t(r) * tr1::ROOM_SIZE;
        const int dx = x - at<int32_t>(const_cast<uint8_t*>(p), tr1::ROOM_X), dz = z - at<int32_t>(const_cast<uint8_t*>(p), tr1::ROOM_Z);
        if (dx < 1024 || dz < 1024 || dx >= 1024 * (at<int16_t>(const_cast<uint8_t*>(p), tr1::ROOM_NX) - 1) || dz >= 1024 * (at<int16_t>(const_cast<uint8_t*>(p), tr1::ROOM_NZ) - 1)) continue;
        int16_t room = int16_t(r);
        int ceiling = 0;
        const int h = floor_at(x, y - 256, z, &room, &ceiling);
        if (room != r || h == tr1::NO_HEIGHT || std::abs(h - y) > 64 || y - ceiling < 740) continue;
        at<int32_t>(lara, tr1::ITEM_POS_X) = x; at<int32_t>(lara, tr1::ITEM_POS_Y) = h; at<int32_t>(lara, tr1::ITEM_POS_Z) = z;
        at<int16_t>(lara, tr1::ITEM_ROT_Y) = yaw_of(yaw);
        if (room != at<int16_t>(lara, tr1::ITEM_ROOM)) reinterpret_cast<NewRoomFn>(g_base + tr1::RVA_ITEM_NEW_ROOM)(item_index(lara), room);
        lara_go_cancel();
        lara_stand(lara);
        at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) = 0;                  // she may come out of the pool
        at<int16_t>(tr1::lara_info(), tr1::INFO_AIR) = 1800;
        at<int16_t>(lara, tr1::ITEM_ROT_X) = 0;
        // The camera comes with her: behind her, over her shoulder.
        const double a = yaw * kPi / 180;
        const int back[3] = {x - int(1250 * std::sin(a)), h - 900, z - int(1250 * std::cos(a))};
        int16_t eye = room;
        const bool clear = floor_at(back[0], back[1], back[2], &eye) != tr1::NO_HEIGHT;
        int32_t* const camera = &at<int32_t>(g_base, tr1::RVA_CAMERA_POS_X);
        for (int i = 0; i < 3; ++i) camera[i] = clear ? back[i] : i == 1 ? h - 700 : i ? z : x;
        at<int16_t>(g_base, tr1::RVA_CAMERA_ROOM) = clear ? eye : room;
        int16_t* const view = &at<int16_t>(g_base, tr1::RVA_MOVE_REF_YAW);         // the angle the mouse turns: else it keeps the one of the last room
        view[0] = view[1] = yaw_of(yaw);
        map_walked(x, h, z, room);
        log("quest: she stands at %.2f %.2f, %d, in room %d", bx, bz, h, int(room));
        return true;
    }
    Carry c;                                                    // Kingsmere's ground lies over its room's floor, a quay over the water
    c.x = bx; c.z = bz; c.y = y; c.yaw = float(yaw);
    if (carriedOff::put(lara, c)) { log("quest: she stands at %.2f %.2f, %d", bx, bz, y); return true; }
    log("quest: nowhere to stand at %.2f %.2f, %d", bx, bz, y);
    return false;
}
