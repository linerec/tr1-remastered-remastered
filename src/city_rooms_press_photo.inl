// A part of city_rooms_press.cpp: the darkroom of the Courier. What comes up in the bath is the last thing Lara has really done, by
// the player's own games (city_fame.h): a picture for every chapter, drawn as somebody with a long lens would have got it.
namespace trmod { namespace city { namespace play { namespace {
namespace photo {
constexpr int W = 640, H = 480;
constexpr uint32_t g(int v) { return 0xFF000000u | uint32_t(v) << 16 | uint32_t(v) << 8 | uint32_t(v); }
uint32_t grey(int v, int a = 255) { return uint32_t(a) << 24 | uint32_t(v) << 16 | uint32_t(v) << 8 | uint32_t(v); }
// Her, from behind or in profile, too far off to be sure: a plait, two holsters, boots. g0: the ground under them; s: 1 is 190 dots tall.
void her(Canvas& c, float x, float g0, float s, int way = 1, bool arm = false) {
    const auto X = [&](float v) { return x + v * s * way; };
    const auto Y = [&](float v) { return g0 - v * s; };
    const uint32_t k = g(24);
    c.disc(X(2), Y(176), 13 * s, 16 * s, k);
    c.shape({X(-16), Y(158), X(18), Y(158), X(14), Y(106), X(18), Y(86), X(-14), Y(86), X(-11), Y(106)}, k);
    c.shape({X(-14), Y(88), X(2), Y(88), X(-5), Y(0), X(-23), Y(0)}, k); c.shape({X(3), Y(88), X(18), Y(88), X(30), Y(0), X(13), Y(0)}, k);
    c.lines({X(-14), Y(154), X(-30), Y(124), X(-19), Y(98)}, k, 8 * s);
    if (arm) c.lines({X(16), Y(154), X(36), Y(172), X(52), Y(196)}, k, 8 * s); else c.lines({X(16), Y(154), X(31), Y(126), X(22), Y(98)}, k, 8 * s);
    c.lines({X(-7), Y(182), X(-22), Y(160), X(-22), Y(128), X(-14), Y(108)}, k, 6 * s);
    c.box((std::min)(X(-20), X(-12)), Y(96), 8 * s, 20 * s, k); c.box((std::min)(X(14), X(22)), Y(96), 8 * s, 20 * s, k);
}
void hills(Canvas& c, float base, float high, int n, uint32_t ink, unsigned seed, bool snow = false) {
    std::vector<float> p = {0, float(H)};
    for (int i = 0; i <= n; ++i) {
        unsigned r = (seed + unsigned(i) * 131u) * 2654435761u;
        r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;           // no two hills alike
        p.push_back(W * float(i) / n); p.push_back(base - high * (.20f + .80f * float(r >> 24) / 255.f) * (i % 2 ? 1.f : .62f));
    }
    p.push_back(float(W)); p.push_back(float(H));
    c.shape(p, ink);
    if (snow) for (size_t i = 4; i + 3 < p.size() - 2; i += 2) if (p[i + 1] < p[i - 1] && p[i + 1] < p[i + 3]) c.shape({p[i], p[i + 1], p[i] - 18, p[i + 1] + 26, p[i] - 5, p[i + 1] + 20, p[i] + 6, p[i + 1] + 31, p[i] + 20, p[i + 1] + 24}, g(236));
}
void sea(Canvas& c, float y, int v) {
    c.box(0, y, W, H - y, g(v));
    for (int i = 0; i < 90; ++i) { const unsigned r = unsigned(i + 5) * 2654435761u; const float yy = y + 4 + float((r >> 9) % unsigned(H - int(y) - 6)), l = 12 + (yy - y) * .22f; const float xx = float(r % W); c.line(xx, yy, xx + l, yy, grey(v + 56, 150), 1.5f); }
}
void scene(Canvas& c, int chapter) {
    c.box(0, 0, W, H, g(178));
    for (int i = 0; i < 24; ++i) c.box(0, float(i) * 12, W, 12, grey(226 - i * 3, 200));                                  // a sky
    switch (chapter) {
    case fame::Peru:                                            // a door in a mountain, a king's size
        hills(c, 250, 190, 9, g(128), 5, true); hills(c, 330, 90, 7, g(92), 9);
        c.box(210, 150, 230, 290, g(70)); c.shape({200, 150, 450, 150, 420, 116, 230, 116}, g(82)); c.box(262, 196, 126, 244, g(16));
        for (int i = 0; i < 6; ++i) c.line(210, 190.f + i * 42, 440, 190.f + i * 42, g(52), 2);
        for (float x : {238.f, 412.f}) { c.disc(x, 214, 26, 34, 0x50FFFFFF); c.disc(x, 214, 8, 13, g(250)); }
        c.box(0, 436, W, 44, g(150)); her(c, 150, 446, .66f); break;
    case fame::Greece:                                          // the washing, and under it
        c.shape({180, 480, 214, 210, 250, 150, 392, 140, 436, 220, 470, 480}, g(96)); c.shape({250, 152, 330, 146, 340, 300, 300, 480, 214, 480, 214, 300}, g(118));
        c.box(262, 84, 118, 66, g(196)); c.shape({254, 86, 320, 56, 388, 86}, g(120)); c.disc(348, 74, 20, 20, g(136)); for (int i = 0; i < 4; ++i) c.box(276.f + i * 26, 104, 9, 16, g(40));
        c.lines({0, 226, 120, 250, 236, 240}, g(40), 2.5f); for (int i = 0; i < 6; ++i) { const float x = 14.f + i * 34; c.shape({x, 232.f + i * 2, x + 26, 236.f + i * 2, x + 24, 286.f + i * 2, x + 3, 282.f + i * 2}, i % 3 ? g(240) : g(206)); }
        c.box(0, 440, W, 40, g(120)); her(c, 540, 446, .72f, -1); break;
    case fame::Egypt:
        c.disc(500, 96, 40, 40, g(250)); c.shape({60, 330, 220, 130, 380, 330}, g(140)); c.shape({220, 130, 380, 330, 262, 330}, g(104));
        c.shape({430, 330, 440, 116, 452, 96, 464, 116, 474, 330}, g(88)); for (int i = 0; i < 7; ++i) c.box(445, 130.f + i * 26, 14, 10, g(130));
        c.box(0, 326, W, 154, g(204)); for (int i = 0; i < 7; ++i) c.lines({0, 350.f + i * 20, 200, 342.f + i * 20, 420, 356.f + i * 20, 640, 344.f + i * 20}, g(182), 3); her(c, 330, 440, .80f); break;
    case fame::Atlantis:
        sea(c, 300, 100); c.shape({180, 306, 230, 236, 280, 236, 300, 196, 350, 196, 366, 236, 420, 236, 470, 306}, g(60)); c.disc(330, 120, 86, 46, 0xB0E8E8E8); c.disc(390, 84, 100, 48, 0xA0DADADA); c.disc(300, 166, 40, 44, 0xB0F4F4F4);
        c.shape({80, 420, 200, 424, 184, 446, 98, 446}, g(20)); her(c, 142, 428, .42f, -1); break;
    case fame::Cat:
        c.box(0, 420, W, 60, g(196)); c.shape({210, 430, 216, 250, 250, 180, 240, 96, 262, 60, 282, 90, 336, 90, 356, 60, 378, 96, 368, 180, 410, 260, 430, 430}, g(74)); c.shape({250, 180, 368, 180, 356, 430, 262, 430}, g(94));
        c.disc(280, 122, 10, 6, g(240)); c.disc(338, 122, 10, 6, g(240)); c.line(309, 250, 309, 430, g(60), 4); her(c, 500, 436, .50f, -1); break;
    case fame::Hive:
        hills(c, 380, 60, 8, g(80), 3); c.shape({120, 480, 240, 346, 400, 340, 540, 480}, g(48)); for (int i = 0; i < 12; ++i) c.disc(300 + 34 * std::sin(i * .9f), 330.f - i * 24, 34.f + i * 5, 26.f + i * 3, grey(214 - i * 5, 170)); her(c, 96, 456, .60f); break;
    case fame::GreatWall:
        hills(c, 300, 140, 7, g(136), 21); hills(c, 380, 90, 6, g(110), 4);
        c.shape({0, 330, 130, 300, 250, 220, 380, 250, 520, 160, 640, 190, 640, 236, 520, 206, 380, 296, 250, 268, 130, 346, 0, 380}, g(66)); for (int i = 0; i < 26; ++i) { const float x = i * 25.f, y = x < 130 ? 330 - x * .23f : x < 250 ? 300 - (x - 130) * .67f : x < 380 ? 220 + (x - 250) * .23f : x < 520 ? 250 - (x - 380) * .64f : 160 + (x - 520) * .25f; c.box(x, y - 10, 13, 14, g(66)); }
        c.box(478, 92, 92, 96, g(56)); c.box(506, 128, 34, 40, g(16)); c.box(470, 82, 108, 14, g(70)); her(c, 250, 230, .34f); break;
    case fame::Venice:
        for (int i = 0; i < 7; ++i) { c.box(i * 92.f, 60.f + (i * 37) % 60, 90, 300, g(140 - (i % 3) * 18)); for (int q = 0; q < 6; ++q) c.box(i * 92.f + 14 + (q % 2) * 40, 100.f + (i * 37) % 60 + (q / 2) * 62, 20, 34, g(54)); }
        sea(c, 356, 84); c.shape({250, 292, 400, 262, 432, 276, 300, 324}, g(238)); c.shape({250, 292, 300, 324, 292, 306}, g(120)); her(c, 338, 286, .34f);
        for (int i = 0; i < 26; ++i) { const unsigned r = unsigned(i + 2) * 2654435761u; c.disc(250 + float(r % 160), 330 + float((r >> 12) % 40), 4, 4, g(244)); }
        c.shape({90, 392, 210, 388, 236, 372, 200, 404, 110, 404}, g(16)); break;
    case fame::Rig:
        sea(c, 330, 78); for (float x : {230.f, 300.f, 380.f, 450.f}) c.box(x, 220, 16, 140, g(40)); c.box(200, 170, 290, 56, g(58)); c.box(230, 128, 120, 44, g(86)); c.lines({420, 170, 440, 40, 460, 170}, g(40), 6); for (int i = 0; i < 5; ++i) c.line(424.f + i * 2, 146.f - i * 24, 456.f - i * 2, 146.f - i * 24, g(40), 3);
        c.lines({250, 128, 250, 60, 150, 84}, g(50), 7); c.disc(500, 150, 12, 20, g(252)); c.disc(500, 150, 30, 40, 0x50FFFFFF); c.shape({60, 414, 150, 410, 166, 396, 176, 424, 74, 428}, g(18)); her(c, 112, 414, .36f); break;
    case fame::Tibet:
        hills(c, 330, 290, 7, g(150), 33, true); c.shape({330, 480, 360, 300, 560, 290, 620, 480}, g(90)); c.box(380, 210, 160, 92, g(210)); c.shape({366, 212, 460, 176, 554, 212}, g(70)); for (int i = 0; i < 5; ++i) c.box(394.f + i * 29, 238, 13, 26, g(40));
        c.lines({0, 180, 190, 230, 388, 196}, g(60), 2); for (int i = 0; i < 12; ++i) { const float x = 16.f + i * 31; c.shape({x, 184 + x * .26f * (x < 190 ? 1 : .0f) + (x >= 190 ? 46 - (x - 190) * .17f : 0), x + 20, 188 + x * .26f * (x < 190 ? 1 : .0f) + (x >= 190 ? 44 - (x - 190) * .17f : 0), x + 10, 212 + x * .26f * (x < 190 ? 1 : .0f) + (x >= 190 ? 46 - (x - 190) * .17f : 0)}, i % 2 ? g(238) : g(96)); }
        c.box(0, 430, W, 50, g(236)); her(c, 170, 442, .62f); break;
    case fame::Xian:
        c.shape({90, 200, 550, 200, 600, 168, 500, 150, 320, 96, 140, 150, 40, 168}, g(48)); for (float x : {130.f, 240.f, 380.f, 490.f}) c.box(x, 200, 24, 236, g(70)); c.box(262, 226, 118, 210, g(14)); c.box(318, 226, 4, 210, g(60));
        for (float x : {200.f, 440.f}) { c.disc(x, 262, 40, 44, 0x40FFFFFF); c.disc(x, 262, 20, 25, g(240)); c.line(x, 200, x, 238, g(40), 2); } c.box(0, 432, W, 48, g(120)); for (int i = 0; i < 5; ++i) c.box(0, 330.f + i * 20, W, 14, 0x30F0F0F0); her(c, 192, 446, .70f, 1, true); break;
    case fame::HomeAgain:
        c.box(70, 120, 500, 300, g(150)); c.shape({60, 122, 580, 122, 540, 70, 100, 70}, g(80)); for (int i = 0; i < 6; ++i) for (int j = 0; j < 2; ++j) { const float x = 100.f + i * 80, y = 150.f + j * 120; if (i == 2 && j == 1) continue; c.box(x, y, 42, 72, g(i == 4 && j == 0 ? 8 : 60)); c.line(x + 21, y, x + 21, y + 72, g(200), 3); c.line(x, y + 36, x + 42, y + 36, g(200), 3); }
        c.lines({420, 150, 440, 186, 428, 200, 462, 222}, g(236), 3); c.box(258, 268, 84, 152, g(26)); c.box(0, 418, W, 62, g(196)); for (int i = 0; i < 6; ++i) c.disc(380.f + i * 26, 440, 11, 8, g(30));      // boots, wiped
        c.box(170, 292, 26, 130, g(24)); c.disc(183, 280, 12, 14, g(210)); c.line(196, 330, 228, 330, g(24), 7); c.box(216, 322, 40, 4, g(240)); c.disc(236, 314, 8, 8, g(240)); her(c, 116, 446, .74f); break;
    case fame::Mask:
        c.box(0, 0, W, 300, g(66)); for (int i = 0; i < 9; ++i) c.lines({0, 60.f + i * 10, 160, 40.f + i * 13, 340, 90.f + i * 8, 640, 30.f + i * 12}, grey(210, 70), 9); hills(c, 320, 90, 8, g(150), 12, true); c.box(0, 316, W, 164, g(220));
        for (int i = 0; i < 3; ++i) { const float x = 330.f + i * 90; c.box(x, 290, 60, 44, g(50)); c.shape({x - 8, 292, x + 30, 264, x + 68, 292}, g(238)); c.box(x + 22, 308, 14, 14, g(248)); } her(c, 170, 440, .74f); break;
    case fame::Vegas:
        c.box(0, 0, W, H, g(26)); for (int i = 0; i < 9; ++i) { c.box(i * 74.f, 250.f - (i * 53) % 120, 60, 240, g(50)); for (int q = 0; q < 16; ++q) if ((i * 7 + q * 5) % 3) c.box(i * 74.f + 8 + (q % 4) * 12, 270.f - (i * 53) % 120 + (q / 4) * 22, 6, 9, g(200)); }
        c.shape({180, 110, 420, 90, 470, 150, 420, 206, 180, 190}, g(230)); c.text(L"YOU ARE", L"Georgia", 34, g(20), 180, 108, 250, Canvas::CENTRE, true); c.text(L"HERE", L"Georgia", 40, g(20), 180, 142, 250, Canvas::CENTRE, true);
        for (int i = 0; i < 22; ++i) c.disc(186.f + i * 11.5f, i % 2 ? 100.f : 205.f, 4, 4, g(255)); c.box(310, 200, 12, 250, g(90)); c.box(0, 440, W, 40, g(96)); c.disc(196, 392, 96, 74, grey(210, 120)); her(c, 196, 454, .72f); break;
    case fame::India:
        c.box(180, 170, 280, 270, g(108)); c.shape({200, 172, 320, 40, 440, 172}, g(90)); for (int i = 0; i < 6; ++i) c.line(214.f + i * 9, 164.f - i * 20, 426.f - i * 9, 164.f - i * 20, g(60), 4); c.box(282, 270, 76, 170, g(18));
        for (int i = 0; i < 26; ++i) { const unsigned r = unsigned(i + 9) * 2654435761u; const float x = i % 2 ? float(r % 200) : 440 + float(r % 200), y = 60 + float((r >> 10) % 330); c.disc(x, y, 46, 22, g(40 + (i * 13) % 50)); }
        c.lines({640, 110, 500, 122, 430, 116}, g(26), 12); c.disc(486, 88, 19, 23, g(22)); c.disc(486, 60, 14, 13, g(22)); c.box(458, 44, 56, 7, g(250)); c.box(471, 20, 30, 26, g(250)); c.box(471, 38, 30, 6, g(60)); c.lines({496, 104, 520, 140, 506, 166}, g(22), 6);
        c.box(0, 436, W, 44, g(130)); her(c, 226, 450, .60f); break;
    case fame::Pacific:
        sea(c, 330, 150); c.shape({0, 480, 0, 400, 220, 372, 460, 396, 640, 380, 640, 480}, g(214)); for (int i = 0; i < 5; ++i) { const float x = 60.f + i * 130, t = 130.f + (i * 41) % 60; c.lines({x, 420, x + 14, 280, x + 30, t}, g(36), 9); for (int q = 0; q < 7; ++q) { const float a = 3.4f + q * .46f; c.lines({x + 30, t, x + 30 + 36 * std::cos(a), t + 26 * std::sin(a), x + 30 + 72 * std::cos(a), t + 26 * std::sin(a) + 26}, g(30), 7); } }
        c.shape({380, 330, 420, 200, 460, 196, 470, 330}, g(176)); c.box(432, 232, 22, 22, g(60)); c.shape({360, 330, 560, 316, 590, 350, 350, 356}, g(156)); her(c, 250, 440, .66f); break;
    case fame::London:
        c.box(0, 0, W, 330, g(60)); c.disc(150, 100, 52, 52, g(236)); c.disc(430, 262, 96, 92, g(34)); c.box(334, 262, 192, 90, g(34)); c.box(420, 130, 20, 46, g(34)); c.line(430, 100, 430, 136, g(34), 5);
        for (int i = 0; i < 9; ++i) { c.box(i * 76.f, 320.f + (i * 29) % 40, 74, 160, g(26)); c.box(i * 76.f + 12, 296.f + (i * 29) % 40, 12, 28, g(26)); if (i % 2) c.box(i * 76.f + 40, 350.f + (i * 29) % 40, 12, 16, g(210)); } her(c, 150, 326, .92f); break;
    case fame::Nevada:
        c.shape({0, 300, 40, 220, 170, 214, 200, 300}, g(130)); c.shape({430, 300, 460, 196, 610, 190, 640, 300}, g(120)); c.box(0, 298, W, 182, g(196)); c.shape({300, 298, 340, 298, 560, 480, 80, 480}, g(96)); for (int i = 0; i < 5; ++i) c.shape({319.f - i, 312.f + i * 32, 322.f + i, 312.f + i * 32, 325.f + i * 2, 326.f + i * 36, 315.f - i * 2, 326.f + i * 36}, g(230));
        for (int i = 0; i < 9; ++i) { c.line(i * 80.f, 250, i * 80.f, 400, g(40), 4); } for (int i = 0; i < 6; ++i) c.line(0, 262.f + i * 24, W, 262.f + i * 24, g(70), 1.5f); c.box(420, 280, 130, 66, g(240)); c.text(L"KEEP OUT", L"Georgia", 23, g(20), 420, 300, 130, Canvas::CENTRE, true); her(c, 210, 450, .86f, -1); break;
    case fame::Antarctica:
        hills(c, 300, 150, 8, g(210), 40, true); sea(c, 300, 110); c.shape({0, 480, 0, 380, 180, 356, 420, 372, 640, 350, 640, 480}, g(240)); c.shape({430, 296, 600, 286, 580, 326, 452, 328}, g(40)); c.box(500, 240, 60, 48, g(226)); c.box(520, 206, 18, 36, g(50));
        c.box(60, 300, 120, 70, g(74)); c.shape({50, 302, 120, 268, 190, 302}, g(236)); her(c, 330, 446, .84f); break;
    case fame::Hallows:
        c.box(0, 0, W, H, g(40)); c.disc(320, 250, 190, 180, g(24)); c.box(130, 250, 380, 230, g(24)); c.box(306, 30, 28, 50, g(24)); for (int i = 0; i < 9; ++i) { const float x = 160.f + i * 37; c.disc(x + 9, 246, 9, 12, g(250)); c.box(x, 246, 18, 44, g(250)); c.disc(x + 9, 262, 24, 40, 0x38FFFFFF); }
        c.box(0, 440, W, 40, g(60)); c.box(80, 330, 34, 116, g(12)); c.disc(97, 316, 16, 20, g(180)); c.disc(97, 304, 20, 18, g(12)); her(c, 470, 262, .30f); break;
    case fame::Artifact:
        c.box(0, 0, W, H, g(120)); c.disc(320, 330, 190, 190, g(70)); c.box(130, 330, 380, 150, g(70)); c.disc(320, 336, 156, 156, g(12)); c.box(164, 336, 312, 144, g(12)); for (int i = 0; i < 60; ++i) { const unsigned r = unsigned(i + 4) * 2654435761u; c.turn(float(r % 180), 60 + float(r % 520), 420 + float((r >> 12) % 56)); c.disc(60 + float(r % 520), 420 + float((r >> 12) % 56), 13, 6, g(170 + i % 60)); }
        c.turn(0, 0, 0); c.text(L"LEAVES", L"Georgia", 30, g(20), 210, 128, 220, Canvas::CENTRE, true); her(c, 82, 458, .74f); break;
    default:                                                    // a ship in the desert, eleven days from the sea
        hills(c, 300, 60, 6, g(196), 8); c.box(0, 300, W, 180, g(214)); c.shape({180, 330, 200, 246, 470, 216, 540, 236, 500, 344, 330, 352}, g(58)); c.lines({300, 236, 286, 96}, g(50), 9); c.lines({400, 226, 408, 130}, g(50), 7); c.lines({290, 130, 404, 160}, g(70), 2); for (int i = 0; i < 6; ++i) c.line(230.f + i * 44, 250.f - i * 4, 240.f + i * 40, 336, g(96), 2);
        c.shape({120, 480, 220, 326, 420, 350, 600, 330, 640, 360, 640, 480}, g(226)); her(c, 176, 442, .62f); break;
    }
}
// The negative as it lies: tones 0 black .. 1 white, after an old lens, a shaking hand and film pushed two stops.
std::vector<float> take(int chapter) {
    Canvas c(W, H);
    scene(c, chapter);
    const Pixels& px = c.rgba();
    std::vector<float> a(size_t(W) * H), b(a.size());
    for (size_t i = 0; i < a.size(); ++i) a[i] = float(px[i] & 255) / 255.f;
    for (int turn = 0; turn < 2; ++turn) {                      // out of focus by a hair, and moved a little to the right
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { float s = 0; for (int k = -2; k <= 3; ++k) s += a[size_t(y) * W + size_t((std::min)(W - 1, (std::max)(0, x + k)))]; b[size_t(y) * W + size_t(x)] = s / 6; }
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { float s = 0; for (int k = -1; k <= 1; ++k) s += b[size_t((std::min)(H - 1, (std::max)(0, y + k))) * W + size_t(x)]; a[size_t(y) * W + size_t(x)] = s / 3; }
    }
    uint32_t r = uint32_t(chapter) * 7919u + 77u;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const float u = float(x) / W * 2 - 1, v = float(y) / H * 2 - 1;
        float t = a[size_t(y) * W + size_t(x)];
        t = t * t * (3 - 2 * t) * .72f + t * .28f;                                             // hard paper
        t *= 1 - .30f * (u * u + v * v) * .6f;
        r = r * 1664525u + 1013904223u;
        const float n1 = float(r >> 16) / 65535.f; r = r * 1664525u + 1013904223u;
        t += (n1 + float(r >> 16) / 65535.f - 1) * .13f * (.4f + t * (1 - t) * 3);
        a[size_t(y) * W + size_t(x)] = (std::min)(1.f, (std::max)(0.f, t));
    }
    return a;
}
}

// ================================================================================================ the bath
class Bath final : public Thing {
    Mark dish_;
    enum { Off, In, Up, Held } at_ = Off;
    std::future<std::vector<float>> way_;
    std::vector<float> tone_;
    int chapter_ = 0;
    float t_ = 0;
    Pixels wet_, dry_;
    Later print_;
    uint64_t stamp_ = 0, given_ = 0;
    int shown_ = -1;
    static constexpr int SW = 320, SH = 240;
    static constexpr float kSlow = 17.f;                        // seconds until the light parts have come
    static int last_doing() {
        int best = fame::Before;
        double when = -2;
        for (int c = 0; c < fame::Before; ++c) if (fame::finished(fame::Chapter(c)) && (fame::broke(c) > when || (fame::broke(c) == when && when < 0))) { when = fame::broke(c); best = c; }
        return best;
    }
    float came(float tone) const {                              // the dark comes first, out of nothing
        const float from = 2.2f + 9.f * tone, k = ease((t_ - from) / (kSlow - 9.f));
        return .95f - (.95f - tone * .95f) * k;
    }
    void lay() {
        const int now = int(t_ * 8);
        if (now == shown_ || tone_.empty()) return;
        shown_ = now;
        wet_.resize(size_t(SW) * SH);
        float table[256];
        for (int i = 0; i < 256; ++i) table[i] = came(float(i) / 255.f);
        for (int y = 0; y < SH; ++y) for (int x = 0; x < SW; ++x) {
            float v;
            if (x < 9 || y < 9 || x >= SW - 9 || y >= SH - 9) v = .95f;
            else v = table[int(tone_[size_t(y * 2) * photo::W + size_t(x * 2)] * 255)];
            const uint32_t q = uint32_t(v * 255);
            wet_[size_t(y) * SW + size_t(x)] = 0xFF000000u | q << 16 | q << 8 | q;
        }
        ++stamp_;
    }
public:
    void begin(Play& p) override {
        dish_ = p.mark("np_bath");
        chapter_ = last_doing();
        at_ = In; t_ = 0; shown_ = -1; given_ = 0; tone_.clear(); wet_.clear();
        std::packaged_task<std::vector<float>()> work([c = chapter_]() { return photo::take(c); });
        way_ = work.get_future();
        beside(std::move(work));
        p.say(chapter_ == fame::Before ? "np_dark_old" : "np_dark");
        p.sound("np_slosh", dish_.p, .8f);
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        if (!dish_.there || at_ == Off || (fresh & 15u) || away(p, dish_.p, 2.f)) { at_ = Off; return false; }
        if (tone_.empty() && way_.valid() && way_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            if (!shortage::spare(shortage::Pages, [&] { tone_ = way_.get(); })) { at_ = Off; return false; }      // no memory: no picture this time
        if (tone_.empty()) return true;
        const float was = t_;
        t_ += dt;
        const auto now = [&](float s) { return was < s && t_ >= s; };
        if (at_ == In || at_ == Up) {
            lay();
            if (now(4.5f) || now(10.f)) p.sound("np_slosh", dish_.p, .5f);
            if (now(6.f)) p.say("np_dark_wait");
            if (at_ == In && t_ > kSlow - 1) { at_ = Up; p.say("np_dark_up"); }
            if (pressed && at_ == In && t_ > 1.5f) p.say("np_dark_early");
            if (pressed && at_ == Up) {
                at_ = Held; t_ = 0;
                p.sound("np_slosh", dish_.p, .9f);
                hold();
            } else if (at_ == Up) p.hints.push_back({kAct, "np_key_lift"});
            p.hints.push_back({kDown, "np_key_leave"});
            return true;
        }
        if (pressed && t_ > .5f) { at_ = Off; p.say("np_dark_done"); return false; }
        p.hints.push_back({kAct, "np_key_peg"});
        return true;
    }
    void idle(Play&, float) override { if (at_ != Held) { at_ = Off; wet_.clear(); } }
    void hold() {                                               // the finished print, with what somebody has written under it
        const bool k = ko();
        std::wstring head = chapter_ == fame::Before ? fame::print(fame::Before, fame::Cutting, 0, k) : fame::print(chapter_, fame::Headline, 0, k);
        const double b = fame::broke(chapter_);
        const std::wstring when = chapter_ == fame::Before ? L"1992" : b < 0 ? (k ? L"\ub0a0\uc9dc \uc5c6\uc74c" : L"undated") : date_words(kFirstDay + int(b / 1440) + 1);
        print_.ask([tone = tone_, head, when]() {
            Canvas c(1000, 960);
            c.turn(-1.2f, 500, 480);
            c.box(44, 40, 930, 850, 0x80000000); c.box(34, 28, 930, 850, 0xFFF4F2EA);
            c.turn(0, 0, 0);
            Pixels px = c.rgba();
            const float cs = std::cos(-1.2f * .0174533f), sn = std::sin(-1.2f * .0174533f);
            for (int y = 40; y < 760; ++y) for (int x = 40; x < 980; ++x) {              // the picture itself, laid in by the same small turn
                const float dx = float(x) - 500, dy = float(y) - 480, u = (dx * cs + dy * sn + 500 - 66) / 866.f, v = (-dx * sn + dy * cs + 480 - 60) / 650.f;
                if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
                const float fx = u * (photo::W - 1), fy = v * (photo::H - 1);
                const int ix = (std::min)(int(fx), photo::W - 2), iy = (std::min)(int(fy), photo::H - 2);
                const float ax = fx - ix, ay = fy - iy;
                const auto at = [&](int i, int j) { return tone[size_t(iy + j) * photo::W + size_t(ix + i)]; };
                const uint32_t q = uint32_t((.03f + .93f * ((at(0, 0) * (1 - ax) + at(1, 0) * ax) * (1 - ay) + (at(0, 1) * (1 - ax) + at(1, 1) * ax) * ay)) * 255);
                px[size_t(y) * 1000 + size_t(x)] = 0xFF000000u | q << 16 | q << 8 | q;
            }
            Canvas t(1000, 960);
            t.turn(-1.2f, 500, 480);
            t.text(head, hand(), px_of(34), 0xFF2A3A7A, 70, 726, 850, Canvas::LEFT, false, false, true);
            t.text(when, type_(), 20, 0xFF8A2420, 640, 838, 280, Canvas::RIGHT);
            t.turn(0, 0, 0);
            const Pixels& w = t.rgba();
            for (size_t i = 0; i < px.size(); ++i) if (const uint32_t a = w[i] >> 24; a) {
                uint32_t o = 0;
                for (int q = 0; q < 3; ++q) o |= (((w[i] >> (8 * q) & 255) * a + (px[i] >> (8 * q) & 255) * (255 - a)) / 255) << (8 * q);
                px[i] = o | (std::max)(px[i] >> 24, a) << 24;
            }
            return px;
        });
        dry_.clear();
    }
    bool page(std::vector<uint32_t>& px, int& w, int& h, uint64_t& of) override {
        if (at_ != Held) return false;
        const Pixels* const q = print_.get();
        if (!q || q->size() != 960000u) return false;
        w = 1000; h = 960;
        const uint64_t k = 0x9000000ull + uint64_t(chapter_) * 2 + uint64_t(ko());
        if (given_ != k || px.size() != q->size()) px = *q;
        of = given_ = k;
        return true;
    }
    bool view(float* from, float* look) override {
        if (at_ == Off || !dish_.there) return false;
        const float k = at_ == Held ? 1.f : ease(t_ / 2.2f);
        world(dish_, .04f, mix(.95f, .56f, k), mix(.55f, .30f, k), from); world(dish_, .0f, 0, mix(-.05f, -.02f, k), look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        if ((at_ != In && at_ != Up) || wet_.empty() || !dish_.there) return;
        const int id = canvas("np_print", SW, SH, wet_, stamp_);
        if (id < 0) return;
        const float in = ease(t_ / 1.6f), rock = std::sin(t_ * 1.7f);                          // somebody rocks the dish
        auto q = sheet_at(p, dish_, id, .240f, .180f, true, .006f * rock + .10f * (1 - in), .0025f + .10f * (1 - in), .004f * std::cos(t_ * 1.3f) + .16f * (1 - in));
        q.v[1] += .0012f * rock;
        q.rough = .12f;
        s.push_back(q);
    }
};
} } } }
