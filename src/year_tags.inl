// The things somebody would want kept (included by year_things.inl): fifteen of them, each where its owner uses it, with a
// brown luggage tag; the museum's one room; what lies about on an ordinary Tuesday. year_play.cpp has what they say and do.
struct Spot_ { V3 p; float yaw = 0; bool there = false; };
Spot_ by_door(const char* street, int n, float right, float out) {      // before the n-th door of a street
    const int s = city::street_by_name(street);
    int k = 0;
    Spot_ o;
    for (const auto& c : yearplace::doors()) if (c.street == s && k++ == n) { const V3 q = on_face(c, right, 0, out); o = {{q.x, yearplace::floor(q.x, q.z), q.z}, c.yaw, true}; break; }
    return o;
}
Spot_ by_shop(yearplace::Sign sign, float u, float v, float right, float out) {
    const auto* c = yearplace::named(sign, u, v);
    if (!c) return {};
    const V3 q = on_face(*c, right, 0, out);
    return {{q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, true};
}
Spot_ by_near(float u, float v, float right, float out) {      // before the door nearest to a place
    const auto* c = yearplace::near_door(u, v);
    if (!c) return {};
    const V3 q = on_face(*c, right, 0, out);
    return {{q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, true};
}
Spot_ here(float u, float v, float yaw) { return {{u * B, yearplace::floor(u * B, v * B), v * B}, yaw, true}; }
const std::vector<Spot_>& tag_spots() {
    static std::vector<Spot_> s;
    if (s.empty()) s = {
        by_door("St Agnes Road", 9, 420, 330),               // 0 a video recorder on a kitchen chair
        here(198.2f, 293.0f, .55f),                          // 1 a wooden gauge with two slots, clear of market stalls by the cross
        here(372.6f, 302.4f, 2.6f),                          // 2 a telephone card, on a post by the Dock Road boxes
        here(264.4f, 403.4f, 0),                             // 3 the railway's old sign
        here(331.0f, 47.3f, 1.55f),                          // 4 a sweet jar of plastic sea creatures, at a beach hut
        by_shop(yearplace::CHINESE, 204, 304, 760, 230),               // 5 a spike with a year of torn-off days
        by_shop(yearplace::COOP, 215, 300, -700, 60),               // 6 a dog's lead on a hook
        here(332.6f, 71.5f, 1.6f),                           // 7 a deckchair mended with a summer dress
        by_door("Hazel Street", 3, 460, 300),                // 8 a handbell
        here(343.4f, 181.4f, -1.3f),                         // 9 a boat's name
        by_door("Bankside", 4, 440, 90),                     // 10 a wireless on a sill
        by_door("Garibaldi Street", 5, 400, 210),            // 11 a flowerpot, and what is under it
        here(47.6f, 189.4f, 1.57f),                          // 12 a pair of football boots
        by_near(120, 196, 300, 150),             // 13 a milk bottle with a note in it
        here(187.4f, 233.9f, .75f)};                          // 14 a telescope that looks at whatever there is
    return s;
}
const wchar_t* const kOwner[kTags] = {L"Ada Marsh|_St Agnes Rd", L"Farida Malik|_Market Place", L"Rodel|_m.v. Corazon", L"Len Ormerod|_Stn fitter, 31 yrs", L"Josie Pell|_nine and a half", L"The Laus|_Cheap St", L"Reg|_and Bess",
    L"Joan Tully|_hut 23", L"Miss Okoro|_retired!", L"Arthur Gaunt|_ex Constance", L"Mr & Mrs Vane|_No. 8", L"No. 14|_you know who", L"D. Pike|_No. 9, once", L"No. 27|", L"K.A.S.|_Do NOT move it"};
void hang_tag(Stage& s, int id, V3 knot, const Mat& turn, float size = 1.9f) {
    if (Item* q = s.add(TAG, knot, turn * scale(size), 0xFFFFFF, pic("tag" + std::to_string(id), 160, 320, [=](paint::Canvas& c) {
            std::wstring w = kOwner[id];
            const size_t k = w.find(L'|');
            paint::luggage(c, (w.substr(0, k) + (k + 2 < w.size() ? L"\n" + w.substr(k + 2) : L"")).c_str());
        }))) { q->move = yeargl::HANG; q->loose = 0; q->reach = 26000; q->move = yeargl::SWING; q->loose = 1.4f; }
}
void little_sea(Stage& s, V3 p, float size, uint32_t seed) {      // an octopus, a flipper, a dragon at a pinch
    static const uint32_t ink[] = {0x2E9A4A, 0xD8402C, 0xE8B82A, 0x3078D0, 0xE87A2A, 0x7A4AA0};
    s.add(BALL, p, ry(float(seed)) * rx(float(seed) * 2) * scale(11 * size, 9 * size, 15 * size), ink[seed % 6]);
}
bool can_be(int id, int day) {
    switch (id) {
    case 3: return day >= on(4, 1);                          // until then it hangs where it belongs
    case 4: return day >= on(2, 20);
    case 9: return day >= on(3, 20);
    default: return true;
    }
}
void tags(Stage& s) {
    const auto& at = tag_spots();
    Told told;
    { const std::lock_guard<std::mutex> hold(g_told_lock); told = g_told; }
    for (int i = 0; i < kTags; ++i) {
        const Spot_& q = at[size_t(i)];
        if (!q.there || !can_be(i, s.day) || std::hypot(q.p.x - s.ex, q.p.z - s.ez) > 44 * B) continue;
        const Mat m = face(q.yaw);
        const V3 p = q.p;
        const auto on_ = [&](float x, float y, float z) { return p + m.turn({x, y, z}); };
        const float act = told.active == i ? float(s.t - told.since) : 1e6f;       // seconds since she touched it
        const Mat hang = m * ry(.3f * float(i % 5) - .6f);
        switch (i) {
        case 0:
            if (s.b) { s.add(CHAIR, p, m * scale(1.15f), 0x8A5A34); s.soft(p, 300, 300, q.yaw); s.add(BOX, on_(0, 262, 0), m * scale(190, 44, 150), 0x26282C); s.add(BOX, on_(0, 258, 76), m * scale(120, 14, 3), 0x14161A); hang_tag(s, i, on_(86, 268, 80), hang); }
            if (!s.b && (act > 6 ? std::fmod(s.t, 1.2) < .6 : act > 1.2f)) s.light(on_(58, 270, 84), 16, 0x40FFB0, 1.6f, 9000);        // 12:00, 12:00, 12:00
            break;
        case 1:
            if (s.b) {
                s.add(BOX, on_(0, 250, 0), m * scale(44, 500, 44), 0x6A5238); s.add(BOX, on_(0, 512, 0), m * scale(260, 26, 120), 0xB08A56);
                s.add(BOX, on_(-60, 532, 0), m * scale(76, 16, 14), 0x2A1E14); s.add(BOX, on_(60, 532, 0), m * scale(66, 16, 14), 0x2A1E14);
                hang_tag(s, i, on_(120, 506, 62), hang);
            }
            if (!s.b && act < 3) { s.add(BALL, on_(-60, 600 - 60 * ease(act / 1.2f), 0), m * scale(33, 33, 4), 0xC8CCD0); s.add(BALL, on_(60, 600 - 66 * ease((act - .9f) / 1.2f), 0), m * scale(29, 29, 4), 0xC8CCD0); }
            break;
        case 2:
            if (s.b) { s.pole(p, on_(0, 620, 0), 26, 0x3A4448); s.add(BOX, on_(0, 520, 34), m * scale(92, 58, 3), 0x3A8A7A); s.add(BOX, on_(0, 530, 36), m * scale(92, 12, 2), 0xE8E0C8); hang_tag(s, i, on_(36, 494, 38), hang); }
            break;
        case 3: {
            if (s.b) { for (int k : {-1, 1}) s.pole(on_(430.f * float(k), 0, 0), on_(430.f * float(k), 780, 0), 20, 0x5A4632); s.add(TWO, on_(0, 600, 24), m * scale(1000, 330, 24), 0xFFFFFF, bill(7, L"*KINGSMERE CENTRAL|_national railway", 512, 170)); for (int k = 0; k < 3; ++k) s.add(BALL, on_(k == 0 ? -470.f : k == 1 ? 470.f : -470.f, k == 2 ? 480.f : 730.f, 40), m * scale(16, 16, 6), 0xA8A090); hang_tag(s, i, on_(440, 440, 44), hang); }
            if (!s.b) s.add(BOX, on_(470, 480, 42 + 16 * ease(act < 5 ? act / 2 : 0)), m * rz(act < 5 ? act * 5 : 0) * scale(30, 6, 8), 0xD8C890);        // the last screw
            break;
        }
        case 4:
            if (s.b) { s.add(BOX, on_(0, 150, 0), m * scale(300, 300, 220), 0x7A5C3A); s.soft(p, 440, 340, q.yaw); hang_tag(s, i, on_(70, 420, 70), hang); if (Item* k = s.add(BALL, on_(0, 390, 0), m * scale(74, 96, 74), 0xC8E0E8)) k->tint[3] = .30f; s.add(BALL, on_(0, 486, 0), m * scale(58, 12, 58), 0xD8402C); }
            if (!s.b) for (int k = 0; k < 22; ++k) little_sea(s, on_(44 * std::cos(float(k) * 2.4f) * std::sqrt(float(k % 7) / 7), 320 + 6.5f * float(k) + (act < 4 ? 26 * std::fabs(std::sin(act * 9 + float(k))) * (1 - act / 4) : 0), 44 * std::sin(float(k) * 2.4f) * std::sqrt(float(k % 7) / 7)), .8f, uint32_t(k));
            break;
        case 5:
            if (s.b) { s.add(BOX, on_(0, 190, 0), m * scale(210, 380, 180), 0x8A3028); s.pole(on_(0, 380, 0), on_(0, 640, 0), 4, 0xB8BCC0); const int n = 6 + s.day / 9; for (int k = 0; k < n; ++k) s.add(BOX, on_(0, 386 + 5.f * float(k), 0), m * ry(.4f * std::sin(float(k) * 2.1f)) * scale(108, 3, 128), k % 7 == 6 ? 0xD87068 : 0xF2ECDA); hang_tag(s, i, on_(84, 384, 92), hang); }
            if (!s.b && act < 5) s.add(BOX, on_(0, 390 + 5.f * float(6 + s.day / 9) + 150 * std::exp(-act * 2.2f), 0), m * ry(act) * scale(108, 3, 128), 0xF2ECDA);
            break;
        case 6:
            if (s.b) { s.pole(on_(0, 640, 0), on_(0, 640, 60), 9, 0x2A2C2E); hang_tag(s, i, on_(24, 640, 50), hang); s.add(BALL, on_(-90, 26, 130), m * scale(84, 20, 84), 0x3A6A8A); s.add(BALL, on_(-90, 38, 130), m * scale(66, 10, 66), 0x8AB0C0); }
            if (!s.b) { const float w = act < 6 ? .35f * std::sin(act * 6) * std::exp(-act * .5f) : .03f * std::sin(float(s.t)); V3 a = on_(0, 632, 56); for (int k = 0; k < 8; ++k) { const V3 b = a + m.turn({std::sin(w * float(k + 1)) * 46, -46 * std::cos(w * float(k + 1)), (k == 7 ? 12.f : 0.f)}); s.pole(a, b, k == 7 ? 13.f : 7.f, k == 7 ? 0xC8A050 : 0x7A2A22); a = b; } }
            break;
        case 7:
            if (s.b) { s.add(DECKCHAIR, p, m, 0x2E7AB8); s.soft(p, 330, 460, q.yaw); s.add(BOX, on_(18, 214, 20), m * rx(.9f) * scale(110, 90, 3), 0xF0C8D0); for (int k = 0; k < 9; ++k) s.add(BALL, on_(-22 + 40.f * float(k % 3), 190 + 24.f * float(k / 3), 48 - 30.f * float(k / 3)), m * scale(9), 0xD84060); hang_tag(s, i, on_(118, 380, -180), hang); }
            break;
        case 8: {
            if (s.b) { s.add(BOX, on_(0, 170, 0), m * scale(260, 340, 200), 0x6A4A30); hang_tag(s, i, on_(90, 344, 104), hang); }
            const float w = act < 3.2f ? .9f * std::sin(act * 11) * (1 - act / 3.4f) : 0;
            const Mat r = m * rx(w);
            if (!s.b) { const V3 o = on_(0, 352 + (act < 3.2f ? 170 * ease(act * 3) * ease((3.2f - act) * 3) : 0), 0); s.add(HANDBELL, o, r * scale(1.15f)); }
            break;
        }
        case 9:
            if (s.b) { for (int k : {-1, 1}) s.pole(on_(420.f * float(k), 0, 0), on_(420.f * float(k), 460, 0), 24, 0x6A6458); s.add(TWO, on_(0, 380, 0), m * rz(.02f) * scale(1050, 170, 30), 0xFFFFFF, bill(7, L"*LADY CONSTANCE", 512, 84)); hang_tag(s, i, on_(400, 300, 20), hang); }
            break;
        case 10:
            if (s.b) { s.add(BOX, on_(0, 210, 0), m * scale(240, 420, 150), 0x7A6A58); s.add(BOX, on_(0, 486, 0), m * scale(210, 132, 76), 0x9A2A24); s.add(BOX, on_(-46, 480, 39), m * scale(92, 92, 3), 0xE0D0A8); s.pole(on_(92, 550, 0), on_(150, 830, 0), 3, 0xC8CCD0); hang_tag(s, i, on_(74, 432, 44), hang); }
            if (!s.b) s.light(on_(52, 506, 44), act < 12 ? 40.f : 18.f, 0xFFB050, 1.2f, 12000);
            break;
        case 11: {
            const float lift = act < 7 ? ease(act * 1.6f) * ease((7 - act) * 1.6f) : 0;
            if (s.b) { s.add(BOX, on_(0, 5, 0), m * scale(26, 5, 70), 0xD8B048); s.add(BALL, on_(0, 7, 44), m * scale(20, 4, 20), 0xD8B048); hang_tag(s, i, on_(74, 230, 60), hang); s.pole(on_(74, 0, 60), on_(74, 232, 60), 5, 0x7A6A4A); }
            else s.add(BUCKET, on_(0, 160 * lift, -40 * lift), m * rx(-.5f * lift) * scale(.95f), 0xD84A3A);
            break;
        }
        case 12:
            if (s.b) { s.pole(p, on_(0, 760, 0), 22, 0x4A5458); s.pole(on_(-140, 700, 0), on_(140, 700, 0), 16, 0x4A5458); hang_tag(s, i, on_(110, 694, 14), hang); }
            for (int k : {-1, 1}) if (!s.b) { const float w = (act < 5 ? .5f * std::exp(-act * .7f) : .06f) * std::sin(float(s.t) * 3 + float(k)); const V3 h = on_(-40 + 26.f * float(k), 700, 20), f = h + m.turn({std::sin(w) * 210, -210 * std::cos(w), 0}); s.pole(h, f, 3, 0xE8E0C8); s.add(BOX, f + V3{0, -26, 0}, m * rx(.5f) * rz(w) * scale(44, 40, 118), 0x1E1A18); s.add(BOX, f + V3{0, -44, 6}, m * rx(.5f) * rz(w) * scale(46, 9, 122), 0xC8C0A8); }
            break;
        case 13:
            if (s.b) { for (int k = 0; k < 2; ++k) { s.pole(on_(-30 + 74.f * float(k), 0, 0), on_(-30 + 74.f * float(k), 92, 0), 17, 0xDCE8EA); s.pole(on_(-30 + 74.f * float(k), 92, 0), on_(-30 + 74.f * float(k), 116, 0), 9, k ? 0xDCE8EAu : 0xC8CCD0u); } s.pole(on_(44, 60, 0), on_(48, 150, 4), 7, 0xF4EED8); hang_tag(s, i, on_(-30, 112, 14), hang, 1.5f); }
            break;
        default:
            if (s.b) { s.add(TELESCOPE, p, m * ry(kPi)); s.soft(p, 420, 420); hang_tag(s, i, on_(40, 560, 40), hang); }
            break;
        }
    }
}
// ---- Tuesdays. What is left on benches and walls: a ticket, a list, a fork. She may pocket one; the museum has asked for it.
constexpr int kOrdinary = 8;
const std::vector<Spot_>& tuesday_spots() {
    static std::vector<Spot_> s;
    if (s.empty()) for (const auto& w : {V3{186, 0, 226}, V3{155, 0, 186}, V3{240, 0, 66}, V3{262, 0, 344}, V3{148, 0, 340}, V3{116, 0, 190}, V3{290, 0, 300}, V3{204, 0, 330}}) {
        Spot_ o;
        if (const auto* c = yearplace::near_sill(w.x, w.z)) o = {on_face(*c, s.size() % 2 ? 120.f : -140.f, 426, 27), c->yaw, true};
        s.push_back(o);
    }
    return s;
}
void ordinary(Stage& s, int what, V3 p, float size) {        // small things, in their own size at 1
    const Mat m = ry(.6f) * scale(size);
    const auto on_ = [&](float x, float y, float z) { return p + m.turn({x, y, z}); };
    switch (what % kOrdinary) {
    case 0: s.add(BOX, on_(0, 1, 0), m * scale(14, .6f, 30), 0xF0E0C8); s.add(BOX, on_(0, 1.4f, 9), m * scale(14, .5f, 5), 0xE8702A); break;               // a bus ticket
    case 1: s.add(BOX, on_(0, 1, 0), m * scale(38, .6f, 58), 0xF4F0E2); for (int i = 0; i < 5; ++i) s.add(BOX, on_(-3, 1.6f, -18 + 9.f * float(i)), m * scale(26 - 4.f * float(i % 3), .4f, 1.6f), 0x3A4A7A); break;       // a shopping list
    case 2: s.add(BOX, on_(0, 1.5f, 0), m * scale(7, 2, 38), 0xD8C09A); for (int i : {-1, 1}) s.add(BOX, on_(3.f * float(i), 1.5f, 24), m * scale(2.4f, 2, 14), 0xD8C09A); break;                                      // a chip fork
    case 3: s.add(BALL, on_(0, 5, 0), m * scale(16, 5, 16), 0xC8CCD0); s.add(BALL, on_(0, 8, 0), m * scale(12, 3, 12), 0xB02A24); break;                         // a milk bottle's top
    case 4: s.add(BOX, on_(0, 1, 0), m * scale(24, 1, 24), 0x2A6A4A); s.add(BALL, on_(0, 2, 0), m * scale(7, 1, 7), 0xF0EADA); break;                            // a cloakroom ticket
    case 5: s.pole(on_(-22, 4, 0), on_(24, 4, 0), 3.4f * size, 0x2E7A4A); s.pole(on_(24, 4, 0), on_(30, 4, 0), 3.4f * size, 0xE8B0A8); break;                     // half a pencil
    case 6: s.add(BOX, on_(0, 5, 0), m * scale(40, 10, 26), 0xD8C080); s.add(BOX, on_(0, 5, 14), m * scale(36, 8, 2), 0x6A3A20); break;                              // a matchbox
    default: for (int i = 0; i < 7; ++i) { const float a = float(i) * .9f; s.pole(on_(std::cos(a) * 16, 3, std::sin(a) * 16), on_(std::cos(a + .9f) * 16, 3, std::sin(a + .9f) * 16), 2.4f * size, 0xC87A3A); } break;       // a rubber band the postman dropped
    }
}
void tuesday(Stage& s) {
    if (s.week != 1 || s.rain > .5f) return;
    Told told;
    { const std::lock_guard<std::mutex> hold(g_told_lock); told = g_told; }
    int n = 0;
    for (const auto& q : tuesday_spots()) {
        const int k = n++;
        if (!q.there || k == told.taken || told.brought >= 0 || std::hypot(q.p.x - s.ex, q.p.z - s.ez) > 40 * B) continue;
        if (s.b) ordinary(s, k, q.p, 1.7f);
        else if (const float w = float(std::fmod(s.t + k * .9, 5.2)); w < .5f) s.light(q.p + V3{0, 14, 0}, 46 * std::sin(w * 2 * kPi), 0xFFF4D8, 1.4f, 26000);        // it catches the light
    }
}
// ---- the museum's room, seen through its windows and from within. Verity Lamb's.
constexpr float kMuseumU = 195.6f, kMuseumV = 262.6f, kMuseumYaw = 1.95f;
void museum_room(Stage& s) {
    Told told;
    { const std::lock_guard<std::mutex> hold(g_told_lock); told = g_told; }
    const V3 p = s.at(kMuseumU, kMuseumV, 34);
    if (g_museum_drawn || s.far_(kMuseumU, kMuseumV) > 34) return;
    const Mat m = face(kMuseumYaw);
    const bool open = (s.week >= 3 && s.hour >= 9.3f && s.hour < 16.6f) || told.inside;
    const float day = 1 - s.night, own = .10f + .26f * day * (1 - .4f * s.rain), bulb = (open || s.lamps < .1f) ? .30f : .05f;
    const auto put = [&](Id id, V3 q, const Mat& t = Mat(), uint32_t rgb = 0xFFFFFF, int picture = -1) {        // in the room's light
        Item* k = s.add(id, p + m.turn(q), m * t, rgb, picture);
        if (k) { k->glow = own + bulb; k->reach = 26000; k->tint[1] *= 1 - .06f * bulb; k->tint[2] *= 1 - .28f * bulb; }
        return k;
    };
    if (!s.b) {
        const float yaw = folk_yaw(kMuseumYaw);
        if (open) {
            const V3 v = p + m.turn({-330, 0, -640});
            s.person("officewoman", 1911, v, told.talking ? toward(v, {s.ex, 0, s.ez}) : yaw + .5f * std::sin(float(s.t) * .1f), told.talking ? city::ActTalk : s.t - 60 * std::floor(s.t / 60) < 30 ? city::ActRead : city::ActStand);
        }
        s.light(p + m.turn({0, 1010, 0}), 420, 0xFFD090, .8f * bulb, 26000);
        s.light(p + m.turn({640, 210, -560}), 200, 0xFF7020, .7f + .1f * std::sin(float(s.t) * 6), 26000);
        for (int i = 0; i < 3 && open; ++i) { const float q = std::fmod(float(std::fmod(s.t, 600.)) * .3f + float(i) / 3, 1.f); if (Item* k = s.add(SMOKE, p + m.turn({640, 640 + 300 * q, -560}), ry(-toward(p, {s.ex, 0, s.ez})) * scale(-(60 + 150 * q), 60 + 150 * q, 1), 0xF0F0F0)) k->tint[3] = .25f * (1 - q); }
        return;
    }
    put(TOLLROOM, {}); put(TOLLWALLS, {});
    put(STOVE, {640, 0, -560}, ry(-.7f));
    s.add(BALL, p + m.turn({640, 500, -560}), m * scale(74, 58, 74), 0x3A4A5A)->glow = own; s.pole(p + m.turn({700, 500, -520}), p + m.turn({780, 560, -470}), 14, 0x3A4A5A);
    put(CASE_, {60, 0, -120}, ry(.12f)); put(CASE_GLASS, {60, 0, -120}, ry(.12f));
    put(FIGUREHEAD, {-10, 230, -960}, scale(.86f));
    const Mat side = ry(kPi / 2);                              // a shelf on the left wall: eleven coronation mugs
    put(BOX, {-930, 545, 380 - 740}, side * scale(560, 16, 120), 0x6A4326);
    for (int k = 0; k < 11; ++k) { const V3 q{-930, 553, 130 - 740 + 47.f * float(k)}; s.pole(p + m.turn(q), p + m.turn(q + V3{0, 46, 0}), 18, 0xEDE8DA)->glow = own + bulb; s.pole(p + m.turn(q + V3{0, 16, 0}), p + m.turn(q + V3{0, 30, 0}), 18.6f, k % 2 ? 0x2A4A8A : 0xA82A2A)->glow = own + bulb; }
    put(TRESTLE, {700, 0, 330}, ry(-kPi / 2 + .3f), 0x3A5A50);     // the day-book, and a box of labels nobody has written on yet
    put(BOX, {690, 344, 250}, ry(-kPi / 2 + .5f) * scale(220, 30, 150), 0x7A2A24); put(BOX, {690, 361, 250}, ry(-kPi / 2 + .5f) * scale(206, 4, 140), 0xF4EEDC);
    put(BOX, {720, 360, 480}, ry(-kPi / 2) * scale(150, 64, 110), 0xB08A56);
    for (int k = 0; k < 9; ++k) if (Item* q = put(TAG, {675 + 10.f * float(k), 460 + 6.f * float(k % 3), 440 + 9.f * float(k % 4)}, rx(-.4f) * ry(float(k)) * scale(1.5f), 0xFFFFFF, pic("tagx", 160, 320, [](paint::Canvas& c) { paint::luggage(c, L" "); }))) q->reach = 9000;
    put(CHAIR, {-560, 0, 560}, ry(2.2f) * scale(1.1f), 0x7A5C3A);
    put(SHEET, {690, 364, 250}, ry(-kPi / 2 + .5f) * rx(-kPi / 2) * scale(200, 134, 1), 0xFFFFFF, pic("daybook" + std::to_string(s.day), 400, 268, [&](paint::Canvas& c) { paint::daybook(c, s.day, s.rain > .04f ? 0 : s.fog > .25f ? 1 : s.snow > .05f ? 2 : s.warm > 25 ? 3 : 4); }));
    // Round the walls on a string, by pegs: the counterfoil of every label she has read.
    const V3 line_[3] = {{-880, 1000, -430}, {-300, 985, -1010}, {330, 985, -1005}};
    int peg = 0;
    for (int w = 0; w < 2; ++w) {
        for (int k = 0; k < 8; ++k) { const auto at_ = [&](float f) { return lerp(line_[w], line_[w + 1], f) - V3{0, 150 * f * (1 - f), 0}; }; s.pole(p + m.turn(at_(float(k) / 8)), p + m.turn(at_(float(k + 1) / 8)), 2.2f, 0xC8B890)->glow = own; }
        for (int k = 0; k < 8 && peg < kTags; ++k, ++peg) {
            if (!(told.touched >> peg & 1)) continue;
            const float f = (float(k) + .5f) / 8;
            const V3 a = lerp(line_[w], line_[w + 1], f) - V3{0, 150 * f * (1 - f), 0}, d = line_[w + 1] - line_[w];
            if (Item* q = put(TAG, a, ry(-std::atan2(d.z, d.x)) * rz(.10f * std::sin(float(peg) * 2)) * scale(1.7f), 0xFFFFFF, pic("tag" + std::to_string(peg), 160, 320, [&](paint::Canvas& c) { std::wstring t = kOwner[peg]; const size_t n = t.find(L'|'); paint::luggage(c, (t.substr(0, n) + (n + 2 < t.size() ? L"\n" + t.substr(n + 2) : L"")).c_str()); }))) q->reach = 9000;
        }
    }
    s.pole(p + m.turn({0, 1180, 0}), p + m.turn({0, 1040, 0}), 4, 0x2A2420);      // the lamp
    put(CONE, {0, 1000, 0}, scale(.9f, .34f, .9f), 0x24443C);
    if (Item* q = put(BULB, {0, 1010, 0}, scale(4), 0xFFE0A8)) q->glow = bulb > .1f ? 4.f : .2f;
    put(BOX, {-395, 712, -130}, ry(.12f) * scale(150, 110, 110), 0x3A2A1E);       // on the case: a button is as good as fifty pence
    put(SHEET, {-388, 716, -72}, ry(.12f) * scale(120, 70, 1), 0xFFFFFF, bill(1, L"*50p|_or a button", 256, 150));
    // ---- in the case: three that came by themselves, and hers
    const auto in_case = [&](float x, float z) { return V3{60, 336, -120} + ry(.12f).turn({x, 0, z}); };
    { const V3 q = in_case(-390, 20); put(BOX, q + V3{0, 22, 0}, scale(120, 44, 60), 0xD8C8A8); put(BOX, q + V3{0, 47, 0}, scale(110, 6, 52), 0xC02A2A); }                   // a tin of somebody's buttons
    { const V3 q = in_case(-200, -40); put(BALL, q + V3{0, 40, 0}, scale(44, 40, 44), 0x3A6A9A); put(BOX, q + V3{0, 84, 0}, scale(16, 10, 16), 0xD8B048); }              // a snow globe with no snow
    { const V3 q = in_case(-30, 30); for (int k = 0; k < 6; ++k) put(BOX, q + V3{0, 6 + 11.f * float(k), 0}, ry(.2f * float(k % 3)) * scale(120, 10, 84), kBright[k]); }      // cassettes nobody plays
    if (told.brought >= 0) { const V3 q = p + m.turn(in_case(200, 10)); s.add(BOX, q + V3{0, 8, 0}, m * scale(190, 16, 150), 0xF0EADA)->glow = own + bulb; ordinary(s, told.brought, q + V3{0, 18, 0}, 2.2f); }
    else put(SHEET, in_case(220, 40) + V3{0, 40, 0}, rx(-.7f) * scale(180, 110, 1), 0xFFFFFF, bill(1, L"*(this space|*is for|*a Tuesday)", 400, 240));
    if (told.words[0] >= 0) { put(SHEET, in_case(400, 20) + V3{0, 60, 0}, rx(-.5f) * scale(120, 170, 1), 0xFFFFFF, pic("moon", 256, 360, [](paint::Canvas& c) { paint::luggage(c, L"the moon, 16 Sept. as told to K. Osei"); })); }
}
