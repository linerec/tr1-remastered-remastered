// The year month by month (included by year_things.inl): what the shops put on their glass, baskets on the lamp posts, a banner over the
// street, sheaves and buckets at the doors, cards for the days off; and the singers under the market's tree. One look down any street says
// which month it is.
struct Month { int first, last, glass; };                  // the picture on the glass: paint::window()
const Month kGlass[] = {{on(2, 3), on(2, 14), 0}, {on(3, 10), on(3, 31), 1}, {on(4, 1), on(4, 30), 6}, {on(5, 1), on(5, 31), 10}, {on(6, 1), on(6, 30), 7}, {on(7, 1), on(7, 21), 2},
                         {on(7, 22), on(8, 30), 8}, {on(9, 8), on(10, 12), 3}, {on(10, 13), on(10, 31), 4}, {on(11, 1), on(11, 6), 9}, {on(11, 20), 364, 5}, {0, 5, 5}};
void shop_glass(Stage& s) {
    if (!s.b || still_days(s)) return;
    int glass = -1, n = 0;
    for (const auto& m : kGlass) if (s.day >= m.first && s.day <= m.last) glass = m.glass;
    const bool sale = s.day >= on(1, 2) && s.day <= on(1, 31), sheaf = s.day >= on(9, 20) && s.day <= on(10, 12), summer = s.day >= on(7, 22) && s.day <= on(8, 30);
    const bool shut = s.week == 6 || year::holiday(s.day);
    for (const auto& c : yearplace::shops()) {
        if (c.custom || std::hypot(c.x - s.ex, c.z - s.ez) > 62 * B) continue;
        const uint32_t k = mix(c.seed * 13u + 5u);
        const bool timber = c.module == 37;
        const float sill = timber ? 385.f : 205.f, top = timber ? 1130.f : 1200.f, wide = timber ? 1260.f : 1840.f;
        if (++n > 90) break;
        if (glass >= 0 && k % 100 < (glass == 5 ? 78u : 52u)) {      // a band of paper along the top of the window
            const float h = timber ? 210.f : 260.f;
            const std::string key = "glass" + std::to_string(glass) + (timber ? "t" : "");
            const int ph = timber ? 170 : 146;
            const int id0 = pic_half(key, 1024, ph, 0, [=](paint::Canvas& p) { paint::window(p, glass); });
            const int id1 = pic_half(key, 1024, ph, 1, [=](paint::Canvas& p) { paint::window(p, glass); });
            if (id0 >= 0 && id1 >= 0) for (int n2 : {0, 1})
                if (Item* q = s.add(SHEET, on_face(c, (n2 ? .25f : -.25f) * wide, top - h * .5f, -12), face(c.yaw) * scale(wide * .5f, h, 1), 0xFFFFFF, n2 ? id1 : id0)) { q->reach = 90000; if (s.lamps > .25f && s.hour < 23.f) q->glow = .45f; }
        }
        if (sale && k % 100 < 62 && !yearplace::is(c, yearplace::SAVINGS_BANK)) for (int i = 0; i < 2; ++i) {
            static const wchar_t* const word[] = {L"*SALE", L"*SALE|must end", L"*1/2|PRICE|_or near it", L"*SALE|_again", L"EVERYTHING|*MUST GO|_so must we"};
            on_wall(s, c, (i ? .56f : -.50f) * wide * .5f, sill + 330 + 90.f * float(k >> 7 & 1), 330, 380, k >> 9 & 1 ? 4 : 6, word[(k >> 11 & 3) + unsigned(i)], -12);
        }
        const V3 foot = on_face(c, .36f * wide * (k >> 5 & 1 ? 1.f : -1.f), 0, 300), p{foot.x, yearplace::floor(foot.x, foot.z), foot.z};
        if (!shut && sheaf && k % 7 == 2) { s.add(SHEAF, p, ry(float(k & 7))); s.add(PUMPKIN, p + V3{170, 0, 120}, scale(.8f)); s.soft(p, 330, 330); }
        if (!shut && s.day >= on(3, 10) && s.day <= on(4, 30) && k % 6 == 1) for (int i = 0; i < 3; ++i) { const V3 q = p + face(c.yaw).turn({150.f * float(i) - 150, 0, 60.f * float(i & 1)}); s.add(BUCKET, q, ry(float(i))  * scale(.9f), s.day < on(4, 12) ? 0xF0C828 : i % 2 ? 0xD84060 : 0xF0A040); }
        if (!shut && summer && k % 8 == 3) for (int i = 0; i < 5; ++i) {      // windmills on sticks, in a bucket
            const float a = float(i) * 1.26f; const V3 q = p + V3{70 * std::cos(a), 430 + 30.f * float(i & 1), 70 * std::sin(a)};
            s.pole(p, q, 5, 0xE8E0C8);
            if (Item* m = s.add(STAR, q, face(c.yaw) * scale(.16f), kBright[(i + k) % 6])) { m->glow = 0; m->move = yeargl::SWING; m->loose = 2.4f; m->seed = float(i) * 2; }
        }
        if (summer && c.seed % 13 == 5) on_wall(s, c, 0, sill + 420, 300, 210, 1, L"*GONE FISHING|back on the 18th|_he hopes", -12);
        else if (shut && s.between(7.f, 21.f) && k % 100 < 58) on_wall(s, c, -.30f * wide, sill + 400, 210, 140, k >> 13 & 1 ? 0 : 1, year::holiday(s.day) ? L"*CLOSED|Bank Holiday" : k & 256 ? L"*CLOSED|_it is Sunday" : L"*CLOSED", -12);
    }
}
// What stands on the pavement before them, by month: whoever cooks, whoever sells what grows, whoever sells what one needs.
const wchar_t* const kStands[3][12] = {
    {L"*SOUP|It is January.|_It is soup.",
     L"*HOT CHOCOLATE|with cream|_it is only weather",
     L"*HOT CROSS BUNS|until Easter|_or until they go",
     L"*TABLES OUTSIDE|Mind the pigeon.|_He lives here.",
     L"*ASPARAGUS|until Friday|_He has only one field.",
     L"*STRAWBERRY TEAS|The cream is inside.|_The queue is not.",
     L"*ICED COFFEE|It was hot|_this morning.",
     L"*CRAB SALAD|caught today|_He is still cross.",
     L"*PLUM CRUMBLE|like your gran's|_She has been told.",
     L"*PUMPKIN SOUP|We had one|_left over.",
     L"*SAUSAGE & MASH|until it|_stops raining",
     L"*MINCE PIES|one each|_We saw you."},
    {L"*SPROUTS|half price|_please",
     L"*LEEKS|measured|by hand",
     L"*RHUBARB|pink already",
     L"*NEW POTATOES|the first|_Say hello.",
     L"*RADISHES|They bite back.",
     L"*CHERRIES|stones included",
     L"*TOMATOES|today|_Tomorrow: soup.",
     L"*SWEETCORN|Open wide.",
     L"*PLUMS|Mind the wasp.|_He was first.",
     L"*APPLES|nine sorts|_two opinions",
     L"*CHESTNUTS|Bring your|own fire.",
     L"*SPROUTS|still here|_for Christmas"},
    {L"*DIARIES|half price|_hardly used",
     L"*DRAUGHT TAPE|by the yard|_or by the window",
     L"*PAINT|for the shed|_You said you would.",
     L"*SPADES|for holes|of all kinds",
     L"*HOSEPIPES|Use them|_while you may.",
     L"*DECKCHAIRS|How they open|_is your affair.",
     L"*PADDLING POOLS|The sea is free,|_but cold.",
     L"*FANS|the last two|_We are using one.",
     L"*SCHOOL SHOES|measured twice|_outgrown once",
     L"*TORCHES|It will be dark|_by tea.",
     L"*GLOVES|sold in pairs|_lost singly",
     L"*FAIRY LIGHTS|One is broken.|_We don't know which."},
};
void stands(Stage& s) {
    if (!s.b || still_days(s) || s.week == 6 || year::holiday(s.day) || s.wind > .7f || !s.between(8.4f, 18.f)) return;
    // Genuine pubs/cafes/bistros only (no bakers, curry houses, chip shops, drapers, or ironmongers); bespoke ROOM facades skipped via c.custom.
    static const uint64_t cooks = 1ull << 8 | 1ull << 9 | 1ull << 15 | 1ull << 18 | 1ull << 23 | 1ull << 31 | 1ull << 33 | 1ull << 35 | 1ull << 40 | 1ull << 43 | 1ull << 45 | 1ull << 54 | 1ull << 61,
                          grows = 1ull << 25 | 1ull << 55, needs = 1ull << 19 | 1ull << 22,
                          butcher = 1ull << yearplace::BUTCHER;        // by the names over them (textures.py)
    const int month = almanac::date(s.day).month - 1;
    const bool turkey_days = s.day >= on(12, 1) && s.day <= on(12, 14);
    int n = 0;
    for (const auto& c : yearplace::shops()) {
        if (c.custom || std::hypot(c.x - s.ex, c.z - s.ez) > 50 * B || mix(c.seed * 7u + 1u) % 5 > 2) continue;
        const uint64_t bit = 1ull << yearplace::sign_of(c);
        const bool is_turkey = turkey_days && (butcher & bit);
        const int kind = is_turkey ? 3 : cooks & bit ? 0 : grows & bit ? 1 : needs & bit ? 2 : -1;
        if (kind < 0 || ++n > 24) continue;
        const V3 q = on_face(c, c.seed & 4 ? 560.f : -560.f, 0, 520);
        if (yearplace::road(q.x, q.z)) continue;
        const wchar_t* text = is_turkey ? L"*TURKEYS|Order by the 14th.|_They won't mind." : kStands[kind][month];
        a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c.yaw + .16f * (roll(c.seed) - .5f), kind == 0 ? 2 : kind == 1 || is_turkey ? 1 : 0, text);
    }
}
void hanging_baskets(Stage& s) {                           // from the middle of May until the first gales
    // The calendar only rebuilds every twenty blocks. Select detail at the
    // current eye, not at the previous street corner.
    static V3 basketHooks[260];
    static int count=0;
    if (s.b) {
        count=0;
        for (const auto& p : yearplace::posts()) {
            if (p.kind==3 || std::hypot(p.x-s.ex,p.z-s.ez)>46*B || count>=260) continue;
            const Mat m=face(p.yaw);
            for (float side : {-1.f,1.f}) {
                V3 top{p.x,p.y+1330,p.z};
                basketHooks[count]=top+m.turn({250*side,0,0});
                s.pole(top,basketHooks[count++],7,0x20282A);
            }
        }
        return;
    }
    for (int i=0;i<count;++i) {
        const V3 at=basketHooks[i];
        float dx=at.x-s.ex, dz=at.z-s.ez;
        float d=dx*dx+dz*dz;
        if (d>52000.f*52000.f) continue;
        const Id mesh=d<4100.f*4100.f ? BASKET_ : BASKET_FAR;
        if (Item* q=s.add(mesh,at,ry(float(i)*1.73f),0xFFFFFF)) {
            q->move=yeargl::SWING; q->loose=.27f; q->seed=float(i); q->reach=52000;
        }
    }
}
void banners(Stage& s) {                                   // over the street, on the hooks the lights hang from in December
    if (!s.b || still_days(s)) return;
    static const struct { int first, last; int style; const wchar_t* en; } word[] = {
        {on(1, 6), on(1, 31), 6, L"*JANUARY IS NEARLY OVER"},
        {on(2, 1), on(2, 11), 7, L"*PANCAKE RACE 11 FEBRUARY"},
        {on(2, 15), on(3, 9), 7, L"*MIND THE PUDDLES"},
        {on(3, 10), on(3, 30), 3, L"*CLOCKS GO ON 30 MARCH"},
        {on(4, 1), on(5, 1), 0, L"*VOTE ON 1 MAY  anybody"},
        {on(5, 3), on(6, 14), 6, L"*KINGSMERE IN BLOOM"},
        {on(6, 15), on(6, 29), 4, L"*THE FAIR 26 - 29 JUNE"},
        {on(6, 30), on(7, 20), 7, L"*REGATTA 20 JULY"},
        {on(7, 21), on(8, 30), 6, L"*WELCOME  Mind the gulls"},
        {on(9, 7), on(9, 21), 7, L"*THE LONG RACE 21 SEPT"},
        {on(9, 22), on(10, 5), 6, L"*HARVEST 5 OCTOBER  Tins welcome"},
        {on(10, 6), on(10, 26), 0, L"*CLOCKS GO BACK  Have it again"},
        {on(10, 27), on(11, 9), 4, L"*BONFIRE 5 NOVEMBER"}};
    const decltype(&word[0]) q = [&] { const decltype(&word[0]) none = nullptr; for (const auto& w : word) if (s.day >= w.first && s.day <= w.last) return &w; return none; }();
    if (!q || s.wind > .8f) return;                        // in a gale they take it in
    const std::string bkey = "over" + std::to_string(q - word);
    const int id0 = pic_half(bkey, 1024, 134, 0, [=](paint::Canvas& p) { paint::board(p, q->style, q->en); });
    const int id1 = pic_half(bkey, 1024, 134, 1, [=](paint::Canvas& p) { paint::board(p, q->style, q->en); });
    int n = 0;
    if (id0 >= 0 && id1 >= 0) for (const auto& r : streets_dressed()) {
        if (n++ % 4 || s.far_(r.a.x / B, r.a.z / B) > 110) continue;
        const V3 m = lerp(r.a, r.b, .5f) - V3{0, 330, 0}, d = unit(r.b - r.a);
        const float w = (std::min)(length(r.b - r.a) * .72f, 3300.f), h = w * .13f;
        const float yaw = yaw_of(r.b - r.a);
        s.pole(r.a, m - d * (w * .5f) + V3{0, h * .5f, 0}, 5, 0xD8D4C8); s.pole(r.b, m + d * (w * .5f) + V3{0, h * .5f, 0}, 5, 0xD8D4C8);
        // Opaque canvas core between both printed faces prevents back-side bleed-through and z-fighting.
        if (Item* bk = s.add(BOX, m, face(yaw) * scale(w * .99f, h * .96f, 10), 0xE6E0D0)) bk->reach = 170000;
        for (int side = 0; side < 2; ++side) for (int n2 : {0, 1}) {
            const Mat f = face(yaw + (side ? kPi : 0.f));
            if (Item* k = s.add(SHEET, m + f.turn({(n2 ? .25f : -.25f) * w, 0, 4}), f * scale(w * .5f, h, 1), 0xFFFFFF, n2 ? id1 : id0)) k->reach = 170000;
        }
        s.board.push_back({{m.x, yearplace::floor(m.x, m.z), m.z}, q->en, nullptr});
    }
    // At the two bank holidays of May and in the regatta's week small flags go between.
    const bool small_ = (s.day >= on(5, 2) && s.day <= on(5, 6)) || (s.day >= on(5, 23) && s.day <= on(5, 27)) || (s.day >= on(7, 14) && s.day <= on(7, 21)) || (s.day >= on(8, 22) && s.day <= on(8, 26));
    n = 0;
    if (small_) for (const auto& r : streets_dressed()) if (n++ % 4 == 2 && s.far_(r.a.x / B, r.a.z / B) < 80) bunting(s, r.a, r.b, 260, s.day >= on(7, 14) && s.day <= on(7, 21) ? 2 : 0);
}
// The market's own tree beside the butter cross, and from the sixth of December, when it is dark, the Minster Lane Singers. Nine of them.
Carol g_carol;                                             // what they sing now, for whoever has ears (year_play.cpp)
void market_tree(Stage& s) {
    V3 at;
    if (!yearplace::cross(at) || s.day < on(11, 22)) { if (!s.b) g_carol.on = false; return; }
    if (s.far_(at.x / B, at.z / B) > 150) { if (!s.b) g_carol.on = false; return; }
    const V3 q0 = at + V3{2.3f * B, 0, -1.2f * B}, p{q0.x, yearplace::floor(q0.x, q0.z), q0.z};
    const bool lit = (s.hour > 15.4f || s.hour < 8.3f) && !(s.hour > 1.f && s.hour < 5.5f);
    if (s.b) {
        // Wooden planter tub + crowd barriers around the base, golden garlands, jewel baubles, warm tucked bulbs, star.
        s.add(BOX, p + V3{0, 140, 0}, scale(640, 280, 640), 0x5E3E26);
        s.add(BOX, p + V3{0, 275, 0}, scale(680, 28, 680), 0x7A5434);
        s.add(FIR, p + V3{0, 120, 0}, scale(.72f))->reach = 260000; s.soft(p, 1950, 1950); s.solid.push_back({p.x, p.z, 540, p.y});
        for (int b = 0; b < 8; ++b) {
            const float a = float(b) * (kPi / 4.f), r = 1280.f;
            const V3 bp = p + V3{std::cos(a) * r, 0, std::sin(a) * r};
            s.add(BARRIER, {bp.x, yearplace::floor(bp.x, bp.z), bp.z}, ry(-a + kPi * .5f) * scale(.92f));
        }
        // Golden tinsel garlands looping round the spruce tiers
        for (int g = 0; g < 5; ++g) {
            const float t = .14f + .16f * float(g), y0 = 420 + 2350 * t, r = 820 * std::pow(1 - t, .82f) + 35;
            const int segs = 16;
            for (int j = 0; j < segs; ++j) {
                const float a0 = 2 * kPi * float(j) / segs, a1 = 2 * kPi * float(j + 1) / segs;
                const float sag0 = -48.f * std::sin(float(j % 2) * kPi * .5f), sag1 = -48.f * std::sin(float((j + 1) % 2) * kPi * .5f);
                s.pole(p + V3{std::cos(a0) * r, y0 + sag0, std::sin(a0) * r}, p + V3{std::cos(a1) * r, y0 + sag1, std::sin(a1) * r}, 10, 0xDFB548);
            }
        }
        static constexpr uint32_t kBauble[4] = {0xC82420, 0xE8B830, 0x2464A4, 0xEAE4D6};
        for (int i = 0; i < 64; ++i) {
            const float t = std::pow(float(i) / 64, .82f), a = float(i) * 2.39996f, y = 400 + 2300 * t, r = 740 * std::pow(1 - t, .84f) + 32;
            const V3 k = p + V3{std::cos(a) * r, y - r * .14f, std::sin(a) * r};
            if (Item* m = s.add(BALL, k, scale(24), kBauble[i % 4])) m->reach = 90000;
        }
        for (int i = 0; i < 96; ++i) {
            const float t = std::pow(float(i) / 96, .8f), a = float(i) * 2.4f + .3f, y = 390 + 2320 * t, r = 710 * std::pow(1 - t, .85f) + 28;
            const V3 k = p + V3{std::cos(a) * r, y - r * .16f, std::sin(a) * r};
            const uint32_t warm = (i % 4 == 0) ? 0xFFD880 : (i % 4 == 1) ? 0xFFE8A8 : (i % 4 == 2) ? 0xFFC060 : 0xFFF0C4;
            if (Item* m = s.add(BULB, k, scale(1.0f), warm)) { m->glow = lit ? 4.2f : .12f; m->reach = 75000; }
            if (lit && (i % 2 == 0)) s.light(k, 160, warm, .75f, 220000);
        }
        if (Item* k = s.add(STAR, p + V3{0, 2940, 0}, scale(.95f), 0xFFE488)) { k->glow = lit ? 6.5f : .12f; k->reach = 220000; }
        if (lit) s.light(p + V3{0, 3000, 0}, 950, 0xFFE088, .55f, 320000);
        a_board(s, p + V3{-1350, 0, -1050}, -.6f, 6, L"*CAROLS|here at five|_you know them|_you think");
        return;
    }
    g_carol.on = false;
    if (s.day < on(12, 6) || s.day > on(12, 24) || s.day == 357 || !s.between(16.8f, 20.2f) || s.rain > .45f) return;
    // Two songs an hour of the town's, a breath between; the lanterns, and those who have stopped to listen.
    const double cycle = 74, t = std::fmod(s.t, cycle);
    g_carol.on = t < 62;
    g_carol.tune = 9 + int(std::floor(s.t / cycle)) % 3;
    g_carol.into = t;
    // On the steps of the butter cross, out of the wet, two rows; warm glowing hand-held lanterns illuminate faces & cobbles.
    const V3 mid = at + V3{0, 0, 1.3f * B};
    g_carol.at[0] = mid.x; g_carol.at[1] = at.y + 840; g_carol.at[2] = mid.z;
    static const char* const who[9] = {"oldwoman", "man", "woman", "oldman", "youngwoman", "man", "oldwoman", "youngman", "woman"};
    static constexpr uint32_t kGlow[3] = {0xFFB860, 0xFFA248, 0xFFD080};
    for (int i = 0; i < 9; ++i) {
        const bool back = i % 2 != 0;
        const float a = (float(i) - 4) * .21f, r = back ? 1190.f : 1400.f;
        const V3 q = at + V3{std::sin(a) * r, back ? 220.f : 110.f, std::cos(a) * r};
        const float yaw = a * .8f;
        const city::Act ca = g_carol.on ? (i % 3 == 0 ? city::ActTalkRelaxed : i % 3 == 1 ? city::ActHandsOn : city::ActStand)
                                        : (i % 3 == 1 ? city::ActCough : i % 3 ? city::ActTalk : city::ActListen);
        s.person(who[i], 6100 + uint32_t(i), q, yaw, ca);
        // Hand-held glowing paper lantern carried at chest height in front of each singer, lighting faces & cobbles.
        const V3 lh = q + V3{std::sin(yaw) * 165.f + std::cos(yaw) * (i % 2 ? 68.f : -68.f), 205.f, std::cos(yaw) * 165.f - std::sin(yaw) * (i % 2 ? 68.f : -68.f)};
        const uint32_t ink = kGlow[i % 3];
        if (Item* ln = s.add(LANTERN, lh, ry(-yaw) * scale(.54f), ink)) ln->glow = 1.65f;
        if (i % 2 == 0) {
            s.light(lh + V3{0, 260, 0}, 780, ink, .42f);
            s.light(lh + V3{0, 40, 0}, 620, ink, .18f);
        }
    }
    for (float side : {-1.f, 1.f}) {                        // a lantern on a pole at either end of them
        const V3 l0 = at + V3{side * 1500, 0, 1080}, l{l0.x, yearplace::floor(l0.x, l0.z), l0.z}, top = l + V3{-side * 60, 1010, 0};
        s.pole(l, l + V3{0, 1080, 0}, 13, 0x2A1E16); s.pole(l + V3{0, 1080, 0}, top + V3{0, 70, 0}, 9, 0x2A1E16);
        if (Item* q = s.add(LANTERN, top - V3{0, 400, 0}, scale(.62f), 0xFFC070)) q->glow = 1.35f;      // its globe is 350 above its foot
        s.light(top - V3{0, 50, 0}, 560, 0xFFB860, .65f);
    }
    // Warm fill light beneath the Butter Cross arch (no detached floating pole hanging overhead).
    s.light(at + V3{0, 1180, 900}, 640, 0xFFB860, .55f);
    // The collection tin beside the front row, with a slot across its lid.
    const V3 tin = at + V3{270,110,1690};
    s.add(BOX,tin + V3{0,59,0},scale(94,118,94),0xA42420);
    s.add(BOX,tin + V3{0,119,0},scale(99,6,99),0xCEAD62);
    s.add(BOX,tin + V3{0,123,0},scale(57,2,9),0x261914);
    static const char* const heard[8] = {"oldwoman", "officeman", "schoolgirl", "oldman", "officewoman", "schoolboy", "woman", "man"};
    for (int i = 0; i < 17; ++i) {
        const uint32_t k = 6150 + uint32_t(i);
        const float a = (float(i) - 8) * .145f + .06f * (roll(k) - .5f), r = (i % 2 ? 2.95f : 2.35f) * B + 180 * (roll(k * 3) - .5f);
        const V3 u0 = at + V3{std::sin(a) * r, 0, std::cos(a) * r}, q{u0.x, yearplace::floor(u0.x, u0.z), u0.z};
        s.person(heard[i % 8], k, q, toward(q, at), !g_carol.on ? (i % 2 ? city::ActClap : city::ActTalk) : i % 5 == 1 ? city::ActListen : city::ActStand);
    }
    if (!g_carol.on && t < 64) s.noise("shout", mid, 1, .3f, 210);
}
