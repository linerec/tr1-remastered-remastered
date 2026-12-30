// two_mod_test.cpp: what is tried. Each function works in the game that is on, through the same names (engine.h).

static const char* game_name() { return eng::two() ? "II" : "I"; }
static double dist(const int32_t* a, const int32_t* b) { const double x = double(a[0]) - b[0], y = double(a[1]) - b[1], z = double(a[2]) - b[2]; return sqrt(x * x + y * y + z * z); }

// The addresses, each by what it does: the engine asked and the structures read by hand must agree.
static void proofs() {
    say("-- the addresses in Tomb Raider %s\n", game_name());
    uint8_t* const it = lara();
    const int32_t* const p = pos();
    const int r = f16(now::ITEM_ROOM);
    uint8_t* const rm = now::rooms() + r * now::ROOM_SIZE;
    const int nz = at<int16_t>(rm, now::ROOM_NZ), xi = (p[0] - at<int32_t>(rm, now::ROOM_X)) >> 10, zi = (p[2] - at<int32_t>(rm, now::ROOM_Z)) >> 10;
    const uint8_t* const s = at<uint8_t*>(rm, now::ROOM_SECTORS) + (xi * nz + zi) * now::SECTOR_STRIDE;
    const int rooms = *reinterpret_cast<int16_t*>(g_base + now::RVA_ROOM_COUNT);
    check(r >= 0 && r < rooms && xi > 0 && xi < at<int16_t>(rm, now::ROOM_NX) - 1 && zi > 0 && zi < nz - 1, "her room %d of %d, her sector %d %d inside it", r, rooms, xi, zi);
    int16_t room = static_cast<int16_t>(r);
    void* const f = reinterpret_cast<::tr1::GetFloorFnT>(g_base + now::RVA_GET_FLOOR)(p[0], p[1] - 100, p[2], &room);
    const int h = reinterpret_cast<::tr1::GetHeightFnT>(g_base + now::RVA_GET_HEIGHT)(f, p[0], p[1] - 100, p[2]);
    const int c = reinterpret_cast<::tr1::GetHeightFnT>(g_base + now::RVA_GET_CEILING)(f, p[0], p[1] - 100, p[2]);
    check(f == s || room != r, "GetFloor gives the sector read by hand");
    check(std::abs(h - p[1]) <= 8, "GetHeight: the floor at %d, her feet at %d", h, p[1]);
    check(std::abs(h - static_cast<int8_t>(s[now::SECTOR_FLOOR]) * 256) <= 512 && c < h, "the sector says %d; GetCeiling %d", static_cast<int8_t>(s[now::SECTOR_FLOOR]) * 256, c);
    int16_t a[2] = {1, 1}, b[2] = {1, 1};
    const auto angles = reinterpret_cast<void(__fastcall*)(int, int, int, int16_t*)>(g_base + now::RVA_VECTOR_ANGLES);
    angles(0, 0, 1000, a), angles(1000, -1000, 0, b);
    check(a[0] == 0 && a[1] == 0 && b[0] == 0x4000 && std::abs(b[1] - 0x2000) < 16, "VectorAngles: ahead %d %d, right and up %d %d", a[0], a[1], b[0], b[1]);
    struct GV { int32_t x, y, z; int16_t room, pad; } from = {p[0], p[1] - 600, p[2], static_cast<int16_t>(r), 0}, up = {p[0] + 100, c - 2000, p[2] + 50, static_cast<int16_t>(r), 0};
    using Los = int(__fastcall*)(GV*, GV*);
    reinterpret_cast<Los>(g_base + now::RVA_XLOS)(&from, &up), reinterpret_cast<Los>(g_base + now::RVA_ZLOS)(&from, &up);
    const int clear = reinterpret_cast<Los>(g_base + now::RVA_CLIP_TARGET)(&from, &up);
    GV near_ = from;
    near_.y -= 100;
    const GV asked = near_;
    const int open_x = reinterpret_cast<Los>(g_base + now::RVA_XLOS)(&from, &near_), open_z = reinterpret_cast<Los>(g_base + now::RVA_ZLOS)(&from, &near_);
    const int open_ = reinterpret_cast<Los>(g_base + now::RVA_CLIP_TARGET)(&from, &near_);
    check(!clear && up.y > c - 2000 && up.y < p[1], "the line of sight through the ceiling is cut short: %d at %d of %d", clear, up.y, c - 2000);
    check(open_x == 1 && open_z == 1 && open_ && near_.y == asked.y, "a line in the open is left as it is");
    const uint8_t* const anims = *reinterpret_cast<uint8_t**>(g_base + now::RVA_ANIMS_PTR);
    const uint8_t* const an = anims + f16(now::ITEM_ANIM) * now::ANIM_STRIDE;
    const int first = *reinterpret_cast<const int16_t*>(an + now::ANIM_FIRST_FRAME), last = *reinterpret_cast<const int16_t*>(an + ::tr1::ANIM_FRAME_END);
    check(f16(now::ITEM_FRAME) >= first && f16(now::ITEM_FRAME) <= last, "her animation %d: frame %d of %d to %d", f16(now::ITEM_ANIM), f16(now::ITEM_FRAME), first, last);
    check(at<int16_t>(g_base + now::RVA_OBJECTS, now::OBJECT_NMESHES) == 15, "object 0 is Lara: 15 meshes");
    int32_t sph[64][4] = {};
    const int n = reinterpret_cast<int(__fastcall*)(uint8_t*, int32_t*, int)>(g_base + now::RVA_GET_SPHERES)(it, &sph[0][0], 1);
    double far_ = 0;
    for (int i = 0; i < n && i < 64; ++i) far_ = fmax(far_, dist(sph[i], p));
    check(n == 15 && far_ < 1000 && sph[14][1] < p[1] - 500, "GetSpheres: %d, the furthest %.0f from her feet, her head at %d", n, far_, sph[14][1] - p[1]);
    int32_t tp[4] = {};
    reinterpret_cast<void(__fastcall*)(uint8_t*, int32_t*)>(g_base + now::RVA_TARGET_POS)(it, tp);
    check(dist(tp, p) < 900 && tp[1] < p[1], "GetTargetPosition: her middle, %d above her feet", p[1] - tp[1]);
    const int32_t* const cam = reinterpret_cast<int32_t*>(g_base + now::RVA_CAMERA_POS_X), *const tgt = reinterpret_cast<int32_t*>(g_base + now::RVA_CAMERA_TARGET_X);
    check(dist(tgt, p) < 1100 && dist(cam, tgt) > 200 && dist(cam, tgt) < 2600, "the camera %.0f from what it looks at, that %.0f from her", dist(cam, tgt), dist(tgt, p));
    const float fov = *reinterpret_cast<float*>(g_base + now::RVA_FOV_TAN);
    check(fov > .3f && fov < 1.5f, "the field of view %.3f", fov);
    const int32_t t0 = *reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER);
    run(5);
    check(*reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER) == t0 + 5, "the level's clock: five ticks later five more");
    const int lights = *reinterpret_cast<int32_t*>(g_base + now::RVA_DYN_COUNT);
    check(lights >= 0 && lights <= now::DYN_MAX, "%d moving lights", lights);
    check(*reinterpret_cast<int32_t*>(g_base + now::RVA_FRAME_FRAC) >= 0 && *reinterpret_cast<uint8_t**>(g_base + now::RVA_IFACE_PTR) == g_iface, "the exe's table is found through it");
}

constexpr uint32_t TWO_ITEM_COUNT = 0x434D34;
#include "two_mod_places.inl"
#include "two_mod_features.inl"

static constexpr eng::Rva RVA_VIEW = {0x2CB880, 0x3099C0};       // the view the picture is made with: x y z, then the angles
static void camera_case() {
    say("-- the modern camera in Tomb Raider %s\n", game_name());
    const int32_t* const cam = reinterpret_cast<int32_t*>(g_base + now::RVA_CAMERA_POS_X), *const tgt = reinterpret_cast<int32_t*>(g_base + now::RVA_CAMERA_TARGET_X);
    camera_mod.on = false;
    run(40);
    const int32_t* v = reinterpret_cast<int32_t*>(g_base + RVA_VIEW);
    check(dist(v, cam) < 2, "off: the view is the engine's own (%.1f apart)", dist(v, cam));
    camera_mod.on = true;
    run(20);
    const double k = dist(v, tgt);
    check(k > 230 && k < 1260 && k < dist(cam, tgt), "on: %.0f units from her, close behind her shoulder (the engine's own: %.0f)", k, dist(cam, tgt));
    check(dist(v, camera_render_eye()) < 1, "the engine draws from where the mod said");
}

// What one of the mod's things throws ends that one's tick: the game's own goes on, and so do the others.
static void failing_case() {
    const int32_t& ticks = *reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER);
    const int32_t was = ticks;
    g_thrown = 0;
    g_throws = true;
    run(6);
    g_throws = false;
    check(eng::two() && g_thrown == 12 && ticks == was + 6, "one of the mod's things failed %d times in %d ticks: the game goes on", g_thrown, ticks - was);
}

// Into a stage of the second game and all of it there; back again.
static void carriage_case();
static void skin_case();
static void visit(int level_) {
    const int32_t was[3] = {pos()[0], pos()[1], pos()[2]};
    char cmd[32];
    sprintf_s(cmd, "two %d 60", level_);
    stages::test(cmd);
    run(3);
    check(eng::two() && now::level() == 200 + level_, "in Tomb Raider II, level %d", now::level() - 200);
    if (!eng::two()) return;
    run(level_ == 1 ? 260 : 60);
    // (the scenes two stages open with, in which she cannot move: on the rig she lies there, state 8, in the last one state 9)
    const auto opening = [] { const int s = f16(now::ITEM_STATE); return (s == 8 || s == now::ST_FAST_FALL) && !(f16(now::ITEM_FLAGS) & now::ITEM_AIRBORNE); };
    for (int i = 0; i < 60 && opening(); ++i) run(30);
    check(!opening(), "she is on her feet (state %d, animation %d)", f16(now::ITEM_STATE), f16(now::ITEM_ANIM));
    say("    at %d %d %d room %d state %d anim %d hp %d, water %d, vehicle %d\n", pos()[0], pos()[1], pos()[2], f16(now::ITEM_ROOM), f16(now::ITEM_STATE), f16(now::ITEM_ANIM), f16(now::ITEM_HITPOINTS),
        i16(now::INFO_WATER_STATUS), i16(::tr2::INFO_VEHICLE));
    if (level_ == 1) proofs(), carriage_case(), skin_case(), failing_case(), camera_case();
    if (now::in_vehicle()) driving();
    features();
    check(!g_first_game_asked, "nothing of the first game's was asked there (%d)", g_first_game_asked);
    two_at<int32_t>(0x164C24) = 1;
    box::g_page = 0;
    run(3);
    box::g_page = 0;
    check(!eng::two() && level() == 1 && place()[0] == was[0] && place()[2] == was[2], "back in Caves, where she stood (%s)", where().c_str());
}

// Her carriage (posture_play.h) in this engine: the pose is made once without it and once with it, by the game's own routine. Chest, arms
// and head stand otherwise, her hands hang, the legs and all else of her are to the last bit what they were.
static void carriage_case() {
    const auto pose = [](float much) {
        posture::much() = much;
        posture::carriage().now = {1, 1, 1, 1};
        posture::carriage().when = GetTickCount64();
        reinterpret_cast<void(__fastcall*)(uint8_t*)>(now::RVA_DRAW_LARA.at())(lara());
        return std::vector<uint8_t>(lara(), lara() + now::ITEM_STRIDE);
    };
    const std::vector<uint8_t> info(now::lara_info(), now::lara_info() + 0x160), off = pose(0), on = pose(1), again = pose(0);
    const uint32_t from = now::ITEM_JOINT_MATRICES + posture::Chest * now::JOINT_STRIDE, to = now::ITEM_JOINT_MATRICES + posture::Pieces * now::JOINT_STRIDE;
    check(off == again && !memcmp(off.data(), on.data(), from) && !memcmp(off.data() + to, on.data() + to, off.size() - to) && !memcmp(info.data(), now::lara_info(), info.size()),
          "her carriage: only chest, arms and head are written, and nothing stays");
    posture::Joint a[15], b[15];
    check(posture::read(off.data(), a) && posture::read(on.data(), b), "it is a pose");
    const street::V back = street::unit({-a[7].r.z.x, 0, -a[7].r.z.z});
    const float r = street::dot(b[8].p - a[8].p, back), l = street::dot(b[11].p - a[11].p, back), apart = street::norm(b[8].p - b[11].p) - street::norm(a[8].p - a[11].p);
    float spine = street::dot(a[7].p - a[14].p, {0, 1, 0}), limb = 0;
    for (int k : {9, 10, 12, 13}) limb = std::fmax(limb, std::fabs(street::norm(a[k].p - a[k - 1].p) - street::norm(b[k].p - b[k - 1].p)));
    check(spine > 180 && r > 9 && r < 17 && l > 9 && l < 17 && apart > 1 && apart < 6 && limb < .1f, "she stands (%d, %d): shoulders %.1f and %.1f back, %.1f farther apart, limbs as long as before", f16(now::ITEM_STATE), f16(now::ITEM_ANIM), r, l, apart);
    posture::much() = 1;
}

// Her shoulders' skin (posture_skin.cpp): the game's own routine reads an outfit's file, and what reaches the card has its two bones; a model
// that is not an outfit has none. Then the bones go to the shader as the game hands them over.
static int g_corners = 0, g_sewn_corners = 0, g_bag_corners = 0;
static void* __fastcall card_mesh(const int32_t* data, int kind, int index) {
    if ((kind == 2 || kind == 4) && index == 2 && data && data[0] > 0) {
        const auto* c = reinterpret_cast<const posture::Corner*>(data + 2 + ((data[0] * 2 + 2) >> 2));
        g_corners += data[1];
        for (int i = 0; i < data[1]; ++i) for (int k = 0; k < 3; ++k) { const auto& q = *posture::next(c, i * (kind == 2 ? posture::kCorner : posture::kFine)); g_sewn_corners += q.weight[k] && q.bone[k] >= posture::kCollar30; g_bag_corners += q.weight[k] && q.bone[k] == posture::kPack; }
    }
    return box::i_mesh(data, kind, index);
}
static void skin_case() {
    const auto read = [](const char* name) {
        static uint8_t slot[0x100];
        memset(slot, 0, sizeof slot);
        std::memcpy(slot, &name, sizeof name);
        g_corners = g_sewn_corners = g_bag_corners = 0;
        void*& path = box::at<void*>(box::g_iface, 0x10);                                 // (all her outfits lie in the first game's folder: the program knows)
        void* const was = path;
        path = reinterpret_cast<void*>(static_cast<void(__fastcall*)(const char*, char*)>([](const char* n, char* out) { sprintf_s(out, 64, "%s", n); }));
        reinterpret_cast<void(__fastcall*)(uint8_t*)>(now::RVA_HD_LOAD_SLOT.at())(slot);
        path = was;
        return g_corners;
    };
    const int hand = read("HAND_BARE_REST"), hand_sewn = g_sewn_corners, all = read("OUTFIT_TR1_CLASSIC"), sewn = g_sewn_corners, bag = g_bag_corners;
    check(hand > 100 && !hand_sewn, "a hand is as it was (%d corners)", hand);
    check(all == 8382 && sewn > 400 && sewn < 1400 && posture::sewn(), "an outfit has its skin on her shoulders (%d of %d corners)", sewn, all);
    check(bag > 700 && bag < 1000 && !(read("OUTFIT_TR1_GYM"), g_bag_corners), "her rucksack has a bone of its own (%d corners), and the clothes of the house have none", bag);
    box::at<int32_t>(box::g_iface, 0xAE4) = 1;                                              // the costumes' fine version
    const int fine = read("OUTFIT_TRX_RUNNER_1"), fine_sewn = g_sewn_corners;
    box::at<int32_t>(box::g_iface, 0xAE4) = 0;
    const int plain = read("OUTFIT_TRX_RUNNER_1"), plain_sewn = g_sewn_corners;
    check(fine > plain && fine_sewn > 200 && plain_sewn > 200, "a costume, fine (%d of %d corners) and plain (%d of %d)", fine_sewn, fine, plain_sewn, plain);
    auto* const m = reinterpret_cast<float*>(both::RVA_SKIN_MATRICES.at());
    const std::vector<float> kept(m, m + 384);
    for (int i = 0; i < 384; ++i) m[i] = i % 12 == 0 || i % 12 == 5 || i % 12 == 10 ? 1.f : 0.f;
    m[12 * posture::ArmL + 11] = 9;                                                       // the left arm 9 ahead
    reinterpret_cast<void(__fastcall*)(float*)>(box::at<void*>(box::g_iface, 0x220))(m);
    check(m[12 * 30 + 11] == 0 && m[12 * 31 + 11] == 9 && m[12 * 31] == 1 && m[12 * 29 + 11] == 0, "her collarbones are reckoned when the bones go to the shader (%.1f, %.1f)", m[12 * 30 + 11], m[12 * 31 + 11]);
    posture::packed() = false;                                                              // `hide lara.pack`, and what comes is no body: her face, whose cheek is that bone
    m[12 * 29 + 3] = 77;
    reinterpret_cast<void(__fastcall*)(float*)>(box::at<void*>(box::g_iface, 0x220))(m);
    check(m[12 * 29] == 1 && m[12 * 29 + 3] == 77 && m[12 * 29 + 7] == 0, "her face keeps its thirtieth bone (%.0f)", m[12 * 29 + 3]);
    posture::packed() = true;
    std::copy(kept.begin(), kept.end(), m);
}

// The stage's end: its last scene has a camera of its own, and nobody of the mod may lay hands on it.
static void ending_case() {
    std::vector<std::array<int32_t, 5>> own;
    for (const bool mods : {false, true}) {
        all_mods(mods);
        g_scenes.clear();
        g_statistics = 0;
        g_first_game_asked = 0;
        const size_t lines = g_log.size();
        stages::test("two 1 60");
        run(3);
        check(eng::two(), "on the Great Wall again, %s", mods ? "with all of the mod on" : "without the mod");
        two_at<int32_t>(0x164C24) = 1;
        box::g_page = 0;
        run(3);
        box::g_page = 0;
        size_t bad = 0;
        for (size_t i = lines; i < g_log.size(); ++i) bad += g_log[i].find("violation") != std::string::npos || g_log[i].find("shortage") != std::string::npos;
        check(!eng::two() && level() == 1 && g_statistics > 0 && !bad && !g_first_game_asked, "finished: its statistics are shown, and she is back in Caves (%d pages, %zu complaints)", g_statistics, bad);
        if (!mods) own = g_scenes;
    }
    all_mods(false);
    size_t other = 0;
    for (size_t i = 0; i < own.size() && i < g_scenes.size(); ++i) other += own[i] != g_scenes[i];
    check(own.size() > 100 && own.size() == g_scenes.size() && !other, "its last scene is seen as the game has it: %zu and %zu pictures, %zu of them different", own.size(), g_scenes.size(), other);
    for (size_t i = 0; i < own.size() && i < g_scenes.size() && other; ++i)
        if (own[i] != g_scenes[i]) { say("    first at %zu: %d %d %d, with the mod %d %d %d\n", i, own[i][0], own[i][1], own[i][2], g_scenes[i][0], g_scenes[i][1], g_scenes[i][2]); break; }
}

// The first game's cut scenes, by its own loader and its own loop (the runner, 0x43A99): the same question.
static void cut_scene_case(int number) {
    std::vector<std::array<int32_t, 5>> seen[2];
    for (const bool mods : {false, true}) {
        if (g_running) title();
        all_mods(mods);
        if (!fn<int(__fastcall*)(int, int)>(0x40F70)(number, 4)) { check(false, "cut scene %d is there", number); return; }
        global<int16_t>(0x420C32) = 0;
        at<int32_t>(g_iface, 0x6BC) = 1;
        const int32_t* const v = &global<int32_t>(0x2CB880);
        for (int i = 0, over = fn<int(__fastcall*)(int)>(0x5FB0)(1); i < 4000 && !over; ++i, over = fn<int(__fastcall*)(int)>(0x5FB0)(1)) seen[mods].push_back({v[0], v[1], v[2], v[3], v[4]});
        at<int32_t>(g_iface, 0x6BC) = 0;
    }
    all_mods(false);
    size_t other = 0;
    for (size_t i = 0; i < seen[0].size() && i < seen[1].size(); ++i) other += seen[0][i] != seen[1][i];
    check(seen[0].size() > 100 && seen[0].size() == seen[1].size() && !other, "cut scene %d of the first game is seen as the game has it: %zu and %zu pictures, %zu of them different (she is %s)",
          number, seen[0].size(), seen[1].size(), other, ::tr1::lara_item() ? "an item in it" : "none of its items");
}

// `carriage FILE`: a walk, a run, a jump and the pistols in Caves, each tick with and without her carriage into a file (to draw them:
// char name[16], then twice fifteen times place and turn), and her way through the level with it against the one without it.
static const wchar_t* g_carriage = nullptr;
static int carriage_file() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_carriage, L"wb") || !f) return 2;
    at<int32_t>(g_iface, ::tr1::IFACE_OUTFIT) = 1;
    std::vector<std::array<int32_t, 8>> way[2];
    for (int with = 0; with < 2; ++with) {
        check(start(1), "Caves begun");
        all_mods(false);
        posture::much() = float(with);
        run(120);
        const auto step = [&](const char* name, uint32_t keys, int ticks) {
            for (int i = 0; i < ticks; ++i) {
                hold(keys, 1);
                way[with].push_back({pos()[0], pos()[1], pos()[2], f16(now::ITEM_ROT_Y), f16(now::ITEM_STATE), f16(now::ITEM_ANIM), f16(now::ITEM_FRAME), f16(now::ITEM_HITPOINTS)});
                if (!with) continue;
                char label[16] = {};
                strcpy_s(label, name);
                posture::Joint a[15], b[15];
                posture::carriage().when = GetTickCount64() - 33;           // as if a tick had gone by: these come faster
                posture::much() = 1;
                reinterpret_cast<void(__fastcall*)(uint8_t*)>(now::RVA_DRAW_LARA.at())(lara());
                const bool one = posture::read(lara(), b);
                posture::much() = 0;
                reinterpret_cast<void(__fastcall*)(uint8_t*)>(now::RVA_DRAW_LARA.at())(lara());
                check(one && posture::read(lara(), a), "%s %d is a pose (state %d, gun %d)", name, i, f16(now::ITEM_STATE), status());
                posture::much() = 1;
                fwrite(label, 1, sizeof label, f);
                fwrite(a, 1, sizeof a, f);
                fwrite(b, 1, sizeof b, f);
            }
        };
        step("stand", 0, 20);
        step("walk", AHEAD | WALK, 45);
        step("stop", 0, 30);
        step("run", AHEAD, 30);
        step("jump", AHEAD | JUMP, 25);
        step("land", 0, 40);
        i16(now::INFO_REQUEST_GUN) = 1;
        step("draw", DRAW, 1);
        step("ready", 0, 40);
        step("aim", ACTION, 30);
        step("lower", 0, 30);
        step("armed walk", AHEAD | WALK, 30);
        step("holster", DRAW, 1);
        step("done", 0, 40);
        step("back", BACK, 30);
        step("side", now::IN_STEP_LEFT, 20);
        step("end", 0, 30);
    }
    fclose(f);
    say("    her outfit %s\n", posture::sewn() ? "has been loaded, its skin on her shoulders" : "is not loaded here");
    size_t same = 0;
    while (same < way[0].size() && same < way[1].size() && way[0][same] == way[1][same]) ++same;
    check(way[0].size() == way[1].size() && same == way[0].size(), "her way through the level is the same with it and without it: %zu of %zu ticks", same, way[0].size());
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail;
}

int cases(int first, int last) {
    if (g_carriage) return carriage_file();
    check(start(1), "Caves begun");
    all_mods(false);
    run(200);
    say("    %s\n", where().c_str());
    proofs();
    carriage_case();
    skin_case();
    camera_case();
    features();
    for (int n = first; n <= last; ++n) visit(n);
    ending_case();
    for (int n = 0x14; n < 0x18; ++n) cut_scene_case(n);
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail;
}
