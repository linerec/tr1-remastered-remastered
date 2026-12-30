// Ten small living street moments across Kingsmere (role market).
// Built purely from existing city_people.h Acts and yearmodel / city props.
// Each scene runs a 20-44 s loop; never more than two active within sight at once.

namespace {

void moment_wardrobe(Stage& s, V3 o, float t) {
    // 1. Two men with a wardrobe (wide cobbled lane by Le Petit Four, 34 s cycle):
    // carry 3.8 m with ActBearFore/ActBearAft, pause with ActHoldFore/ActHoldAft, set upright to catch breath & debate, lift & continue.
    const float cyc = std::fmod(t, 34.f);
    const float yaw = 1.45f;
    const V3 fwd{std::sin(yaw), 0, std::cos(yaw)}, rgt{std::cos(yaw), 0, -std::sin(yaw)};
    float shift = 0.f;
    bool carried = true;
    bool walking = false;
    float walked = 0.f;
    if (cyc < 10.f) {
        const float f = ease(cyc / 10.f);
        shift = -1.9f + 2.0f * f;
        walking = true;
        walked = 2.0f * f;
    } else if (cyc < 13.f) {
        shift = .1f;
    } else if (cyc < 22.f) {
        shift = .1f;
        carried = false;
    } else if (cyc < 24.5f) {
        shift = .1f;
    } else {
        const float f = ease((cyc - 24.5f) / 9.5f);
        shift = .1f + 1.8f * f;
        walking = true;
        walked = 2.0f + 1.8f * f;
    }
    const V3 mid0 = o + fwd * (shift * M_);
    const V3 mid{mid0.x, yearplace::floor(mid0.x, mid0.z), mid0.z};
    const Mat fy = face(yaw);
    if (carried) {
        // Horizontal carried mahogany wardrobe slung between Fore (+1.25 m) and Aft (-1.25 m).
        const float bob = walking ? 14.f * std::fabs(std::sin(cyc * 5.2f)) : 0.f;
        const V3 wc = mid + V3{0, 390.f + bob, 0};
        s.add(BOX, wc, fy * scale(310, 225, 760), 0x5A3620);
        s.add(BOX, wc + V3{0, 122, 0}, fy * scale(328, 22, 780), 0x482A18);
        s.add(BOX, wc + rgt * 158.f, fy * scale(10, 180, 320), 0x6A4228);
        s.add(BOX, wc + rgt * 158.f + fwd * 360.f, fy * scale(10, 180, 320), 0x6A4228);
        s.add(BALL, wc + rgt * 170.f + fwd * 55.f, scale(14), 0xD4AF48);
        s.add(BALL, wc + rgt * 170.f - fwd * 55.f, scale(14), 0xD4AF48);
        s.soft(mid, 520, 880, yaw, .42f);
        const V3 pf = mid + fwd * (1.25f * M_), pa = mid - fwd * (1.25f * M_);
        s.person("man", 7101, {pf.x, yearplace::floor(pf.x, pf.z), pf.z}, yaw, walking ? city::ActBearFore : city::ActHoldFore, 0, walked);
        s.person("youngman", 7102, {pa.x, yearplace::floor(pa.x, pa.z), pa.z}, yaw, walking ? city::ActBearAft : city::ActHoldAft, 0, walked);
    } else {
        // Resting upright on the flagstones while both men catch their breath and size up the turn.
        const V3 wc = mid + V3{0, 385, 0};
        s.add(BOX, wc, fy * scale(410, 770, 240), 0x5A3620);
        s.add(BOX, wc + V3{0, 396, 0}, fy * scale(440, 32, 265), 0x482A18);
        s.add(BOX, wc - V3{0, 368, 0}, fy * scale(428, 36, 255), 0x462816);
        for (float sx : {-102.f, 102.f}) {
            s.add(BOX, wc + rgt * sx + fwd * 124.f, fy * scale(168, 640, 12), 0x6B4329);
            s.add(BALL, wc + rgt * (sx * .22f) + fwd * 136.f, scale(14), 0xD4AF48);
        }
        s.soft(mid, 520, 340, yaw, .50f);
        const V3 pf = mid + fwd * (1.05f * M_) + rgt * (.25f * M_);
        const V3 pa = mid - fwd * (1.05f * M_) - rgt * (.25f * M_);
        const bool talk = cyc > 16.5f;
        s.person("man", 7101, {pf.x, yearplace::floor(pf.x, pf.z), pf.z}, toward(pf, pa), talk ? city::ActTalkRelaxed : city::ActBreath);
        s.person("youngman", 7102, {pa.x, yearplace::floor(pa.x, pa.z), pa.z}, toward(pa, pf), cyc > 19.f ? city::ActPoint : talk ? city::ActShrug : city::ActBreath);
    }
}

void moment_balloon_tree(Stage& s, V3 o, float t) {
    // 2. A child's balloon caught in a tree (26 s cycle, real tree_b at 244.25, 312.27).
    const float cyc = std::fmod(t, 26.f);
    const float sway = std::sin(t * 1.75f) * (28.f + 42.f * s.wind), swayz = std::cos(t * 1.35f) * (22.f + 35.f * s.wind);
    const V3 ball = o + V3{480.f + sway, 1500.f + 16.f * std::sin(t * 2.4f), -510.f + swayz};
    s.add(BALL, ball, scale(76, 90, 76), 0xE02226);
    s.add(BALL, ball - V3{0, 94, 0}, scale(12, 14, 12), 0xB81C20);
    const V3 tail = ball - V3{sway * .45f, 680.f, swayz * .45f};
    s.pole(ball - V3{0, 96, 0}, tail, 3.4f, 0xF2F0E8);

    const V3 child0 = o + V3{560, 0, -560}, mum0 = o + V3{250, 0, -640}, pass0 = o + V3{820, 0, -470};
    const V3 child{child0.x, yearplace::floor(child0.x, child0.z), child0.z};
    const V3 mum{mum0.x, yearplace::floor(mum0.x, mum0.z), mum0.z};
    const V3 pass{pass0.x, yearplace::floor(pass0.x, pass0.z), pass0.z};
    const float yc = toward(child, ball), ym = toward(mum, ball), yp = toward(pass, ball);

    const city::Act c_act = cyc < 7.f ? city::ActPoint : cyc < 14.f ? city::ActLookUp : cyc < 20.f ? city::ActWave : city::ActLookUp;
    const city::Act m_act = cyc < 6.f ? city::ActLookUp : cyc < 13.f ? city::ActReach : cyc < 18.f ? city::ActShrug : city::ActTalkRelaxed;
    const city::Act p_act = cyc < 9.f ? city::ActLookUp : cyc < 17.f ? city::ActPoint : city::ActLaughLow;
    s.person("girl", 7201, child, yc, c_act);
    s.person("woman", 7202, mum, cyc >= 18.f ? toward(mum, child) : ym, m_act);
    s.person("oldman", 7203, pass, cyc >= 17.f ? toward(pass, mum) : yp, p_act);
}

void moment_dropped_oranges(Stage& s, V3 o, float t) {
    // 3. A dropped bag of oranges and who helps (Market Square SW cobbles, 32 s cycle).
    const float cyc = std::fmod(t, 32.f);
    const V3 own0 = o + V3{-180, 0, 120};
    const V3 own{own0.x, yearplace::floor(own0.x, own0.z), own0.z};

    // Fallen brown paper shopping bag right in front of the shopper.
    const V3 bag0 = o + V3{90, 0, 20};
    const V3 bag{bag0.x, yearplace::floor(bag0.x, bag0.z) + 18.f, bag0.z};
    s.add(BOX, bag, ry(.4f) * rz(1.42f) * scale(95, 130, 58), 0x8C643C);
    s.soft(bag, 170, 140, .4f, .38f);

    // 12 bright oranges roll out over 0..3.5 s, then get gathered one by one during 12.5..26 s.
    static constexpr float kAng[12] = {-0.75f, -0.45f, -0.18f, 0.08f, 0.34f, 0.62f, -0.58f, -0.26f, 0.16f, 0.48f, -0.05f, 0.28f};
    static constexpr float kDist[12] = {0.52f, 0.78f, 0.96f, 0.68f, 0.85f, 0.58f, 1.32f, 1.48f, 1.24f, 1.56f, 1.82f, 1.65f};
    const float roll_f = ease(cyc / 3.4f);
    for (int i = 0; i < 12; ++i) {
        const float pick_t = 12.5f + float(i) * 1.15f;
        if (cyc >= pick_t && cyc < 31.2f) continue;
        const float d = (.20f + kDist[i] * roll_f) * M_;
        const float ox = bag.x + std::cos(kAng[i]) * d, oz = bag.z + std::sin(kAng[i]) * d;
        const float oy = yearplace::floor(ox, oz) + 22.f;
        s.add(BALL, {ox, oy, oz}, scale(22), 0xF27A14);
        s.prop("loose_orange", {ox, oy, oz}, float(i) * .9f + roll_f * 8.f);
    }

    // Shopper reacts, stoops to pick nearby oranges, then thanks both helpers.
    city::Act o_act = city::ActAghast;
    float o_yaw = toward(own, bag);
    if (cyc < 3.5f) o_act = city::ActAghast;
    else if (cyc < 6.0f) o_act = city::ActSorry;
    else if (cyc < 20.5f) o_act = city::ActStoop;
    else if (cyc < 26.5f) { o_act = city::ActNod; o_yaw = toward(own, o + V3{520, 0, -180}); }
    else o_act = city::ActTalkRelaxed;
    s.person("oldwoman", 7301, own, o_yaw, o_act);

    // Helper 1 (youngman from east) and Helper 2 (woman from north-east) walk in, stoop/kneel, hand back, depart.
    const V3 h1_start = o + V3{1560, 0, -240}, h1_pick = o + V3{640, 0, -90}, h1_hand = o + V3{220, 0, -70};
    const V3 h2_start = o + V3{420, 0, 1520}, h2_pick = o + V3{390, 0, 520}, h2_hand = o + V3{160, 0, 440};
    auto helper = [&](const char* kind, uint32_t seed, V3 a, V3 b, V3 c, float delay, city::Act gather_act) {
        V3 p = a;
        float yaw = toward(a, b), walked = 0.f;
        city::Act act = city::ActWalk;
        const float lt = cyc - delay;
        if (lt < 0.f) {
            p = a; yaw = toward(a, b); act = city::ActStand;
        } else if (lt < 5.5f) {
            const float f = ease(lt / 5.5f);
            p = lerp(a, b, f); yaw = toward(a, b); act = city::ActWalk; walked = f * 2.8f;
        } else if (lt < 16.5f) {
            p = b; yaw = toward(b, bag); act = gather_act;
        } else if (lt < 19.0f) {
            const float f = ease((lt - 16.5f) / 2.5f);
            p = lerp(b, c, f); yaw = toward(b, c); act = city::ActWalk; walked = 2.8f + f * 1.1f;
        } else if (lt < 24.5f) {
            p = c; yaw = toward(c, own); act = lt < 22.0f ? city::ActHandOver : city::ActTalkRelaxed;
        } else {
            const float f = ease((lt - 24.5f) / 5.5f);
            p = lerp(c, a, f); yaw = toward(c, a); act = city::ActWalk; walked = 4.0f + f * 2.8f;
        }
        p.y = yearplace::floor(p.x, p.z);
        s.person(kind, seed, p, yaw, act, 0, walked);
    };
    helper("youngman", 7302, h1_start, h1_pick, h1_hand, 2.2f, city::ActKneel);
    helper("woman", 7303, h2_start, h2_pick, h2_hand, 3.4f, city::ActStoop);
}

void moment_chalk_artist(Stage& s, V3 o, float t) {
    // 4. Pavement chalk artist (High St north flagstones, 38 s cycle).
    const float cyc = std::fmod(t, 38.f);
    const V3 art{o.x, yearplace::floor(o.x, o.z) + 5.f, o.z};
    const int p_chalk = pic("moment_chalk_art", 256, 256, [](paint::Canvas& c) { paint::chalk(c, 0); });
    if (Item* d = s.add(DECAL, art, ry(.25f) * scale(620, 1, 520), 0xFFFFFF, p_chalk)) d->reach = 85000;
    // Wooden pastel chalk box and upturned cap for coins.
    const V3 bx = o + V3{-390, 0, 170}, cap = o + V3{370, 0, 210};
    s.add(BOX, {bx.x, yearplace::floor(bx.x, bx.z) + 20.f, bx.z}, ry(.3f) * scale(110, 26, 72), 0x845B36);
    s.add(BALL, {cap.x, yearplace::floor(cap.x, cap.z) + 22.f, cap.z}, scale(62, 24, 62), 0x3A4658);
    const V3 pa0 = o + V3{-120, 0, -340};
    const V3 pa{pa0.x, yearplace::floor(pa0.x, pa0.z), pa0.z};
    s.person("youngwoman", 7401, pa, toward(pa, art), cyc < 26.f ? city::ActKneel : cyc < 33.f ? city::ActStoop : city::ActTalkRelaxed);

    const V3 w10 = o + V3{180, 0, 520}, w20 = o + V3{-160, 0, 540};
    const V3 w1{w10.x, yearplace::floor(w10.x, w10.z), w10.z}, w2{w20.x, yearplace::floor(w20.x, w20.z), w20.z};
    s.person("oldwoman", 7402, w1, toward(w1, art), cyc < 12.f ? city::ActLookRound : cyc < 22.f ? city::ActClap : city::ActTalkRelaxed);
    s.person("boy", 7403, w2, toward(w2, art), cyc < 15.f ? city::ActPoint : cyc < 28.f ? city::ActLookRound : city::ActNod);
}

void moment_scattered_papers(Stage& s, V3 o, float t) {
    // 5. Gust scattering papers across City Hall Square (24 s cycle).
    const float cyc = std::fmod(t, 24.f);
    const float gust = ease(cyc / 3.8f);
    static constexpr float kPx[9] = {0.4f, 0.9f, 1.3f, 0.7f, 1.6f, 1.1f, 0.5f, 1.8f, 1.4f};
    static constexpr float kPz[9] = {-0.3f, 0.2f, -0.5f, 0.6f, 0.3f, -0.1f, -0.7f, -0.2f, 0.7f};
    for (int i = 0; i < 9; ++i) {
        if (cyc > 9.5f + float(i) * 1.05f && cyc < 23.2f) continue;
        const float px = o.x + kPx[i] * M_ * (.25f + .75f * gust) + 25.f * std::sin(t * 2.2f + float(i));
        const float pz = o.z + kPz[i] * M_ * (.25f + .75f * gust) + 20.f * std::cos(t * 1.9f + float(i));
        const float py = yearplace::floor(px, pz) + 8.f + (cyc < 3.8f ? 95.f * std::sin(gust * kPi) * (.4f + .6f * roll(uint32_t(i + 5))) : 0.f);
        s.add(SHEET, {px, py, pz}, ry(float(i) * .8f + gust * 2.5f) * rx(kPi * .5f - (cyc < 3.8f ? .45f * std::sin(gust * kPi) : 0.f)) * scale(88, 124, 1), 0xF2EFE6);
    }
    const V3 m0 = o + V3{0, 0, 0}, m1 = o + V3{360, 0, -60};
    V3 mp = cyc < 4.f ? m0 : cyc < 7.f ? lerp(m0, m1, ease((cyc - 4.f) / 3.f)) : m1;
    mp.y = yearplace::floor(mp.x, mp.z);
    const city::Act m_act = cyc < 3.5f ? city::ActAghast : cyc < 7.f ? city::ActHurry : cyc < 16.5f ? city::ActStoop : cyc < 20.5f ? city::ActSorry : city::ActPapers;
    s.person("officeman", 7501, mp, toward(mp, o + V3{540, 0, 40}), m_act, 0, cyc < 7.f ? cyc * .4f : 2.f);

    const V3 h_far = o + V3{1080, 0, 320}, h_near = o + V3{620, 0, 120};
    V3 hp = cyc < 6.5f ? lerp(h_far, h_near, ease((cyc - 2.f) / 4.5f)) : h_near;
    hp.y = yearplace::floor(hp.x, hp.z);
    const city::Act h_act = cyc < 2.f ? city::ActStand : cyc < 6.5f ? city::ActWalk : cyc < 15.f ? city::ActStoop : cyc < 20.5f ? city::ActHandOver : city::ActNod;
    s.person("youngwoman", 7502, hp, toward(hp, mp), h_act, 0, cyc < 6.5f ? (std::max)(0.f, cyc - 2.f) * .5f : 2.2f);
}

void moment_dog_tugging(Stage& s, V3 o, float t) {
    // 6. Terrier tugging its lead toward a parcel on Queen's Park edge (20 s cycle).
    const float cyc = std::fmod(t, 20.f);
    const float tug = .5f + .5f * std::sin(cyc * 2.1f);
    const V3 man0 = o + V3{-310, 0, 0}, dog0 = o + V3{210 + 95.f * tug, 0, 30.f * std::sin(cyc * 1.4f)}, bait0 = o + V3{560, 0, 0};
    const V3 man{man0.x, yearplace::floor(man0.x, man0.z), man0.z};
    const V3 dog{dog0.x, yearplace::floor(dog0.x, dog0.z), dog0.z};
    const V3 bait{bait0.x, yearplace::floor(bait0.x, bait0.z), bait0.z};
    s.prop("front_dog", dog, toward(dog, bait) + kPi);
    s.add(PARCEL_, bait + V3{0, 45, 0}, ry(.5f) * scale(.75f), 0xC8A474);
    // Lead anchored cleanly from owner's right hand straight to the dog's collar (no floating hoop).
    s.pole(man + V3{90, 355, -20}, dog + V3{-38, 175, 0}, 3.5f, 0x3C2618);
    const city::Act o_act = cyc < 7.f ? city::ActDog : cyc < 12.f ? city::ActTalkRelaxed : cyc < 16.f ? city::ActWatch : city::ActDog;
    s.person("oldman", 7601, man, toward(man, dog), o_act);
    const V3 pass0 = o + V3{120, 0, 560};
    const V3 pass{pass0.x, yearplace::floor(pass0.x, pass0.z), pass0.z};
    s.person("woman", 7602, pass, toward(pass, dog), cyc < 10.f ? city::ActLaughLow : city::ActTalkRelaxed);
}

void moment_map_debate(Stage& s, V3 o, float t) {
    // 7. Two visitors debating directions over an unfolded map by the pier approach (28 s cycle).
    const float cyc = std::fmod(t, 28.f);
    const V3 p10 = o + V3{-220, 0, 0}, p20 = o + V3{220, 0, 40};
    const V3 p1{p10.x, yearplace::floor(p10.x, p10.z), p10.z}, p2{p20.x, yearplace::floor(p20.x, p20.z), p20.z};
    const V3 map_p = lerp(p1, p2, .5f) + V3{0, 485, 85};
    const int p_map = pic("moment_street_map", 256, 256, [](paint::Canvas& c) { paint::calendar(c); });
    const float flip = cyc > 12.f && cyc < 20.f ? .45f : 0.f;
    s.add(TWO, map_p, ry(flip) * rx(-.35f) * scale(265, 200, 4), 0xFAF4E4, p_map);

    city::Act a1 = city::ActPapers, a2 = city::ActListen;
    float y1 = toward(p1, p2), y2 = toward(p2, p1);
    if (cyc < 7.f) { a1 = city::ActPoint; y1 = .4f; a2 = city::ActLookRound; y2 = .4f; }
    else if (cyc < 13.f) { a1 = city::ActTalkRelaxed; a2 = city::ActNo; }
    else if (cyc < 20.f) { a1 = city::ActShrug; a2 = city::ActPoint; y2 = -1.6f; }
    else { a1 = city::ActNod; a2 = city::ActTalkRelaxed; }
    s.person("oldman", 7701, p1, y1, a1);
    s.person("oldwoman", 7702, p2, y2, a2);
}

void moment_barrow_boy(Stage& s, V3 o, float t) {
    // 8. Morning market barrow boy wheeling crates near Market Hall (36 s cycle).
    const float cyc = std::fmod(t, 36.f);
    const float yaw = 1.45f;
    const V3 fwd{std::sin(yaw), 0, std::cos(yaw)};
    float shift = 0.f;
    bool walking = false;
    float walked = 0.f;
    if (cyc < 11.f) {
        const float f = ease(cyc / 11.f);
        shift = -1.4f + 2.8f * f; walking = true; walked = 2.8f * f;
    } else if (cyc < 25.f) {
        shift = 1.4f;
    } else {
        const float f = ease((cyc - 25.f) / 11.f);
        shift = 1.4f - 2.8f * f; walking = true; walked = 2.8f + 2.8f * f;
    }
    const float byaw = cyc >= 25.f ? yaw + kPi : yaw;
    const V3 bfwd{std::sin(byaw), 0, std::cos(byaw)};
    const V3 boy0 = o + fwd * (shift * M_);
    const V3 boy{boy0.x, yearplace::floor(boy0.x, boy0.z), boy0.z};
    const V3 cart0 = boy + bfwd * (0.72f * M_);
    const V3 cart{cart0.x, yearplace::floor(cart0.x, cart0.z), cart0.z};
    s.prop("front_cart", cart, byaw);
    s.prop("loose_tray", cart + V3{0, 290, 0}, byaw);
    s.prop("loose_apple", cart + V3{45, 345, 30}, 0.4f);
    s.prop("loose_orange", cart + V3{-45, 345, -20}, 1.2f);
    s.prop("loose_orange", cart + V3{10, 345, -45}, 2.1f);

    const V3 cust0 = o + fwd * (2.55f * M_) + V3{0, 0, 260};
    const V3 cust{cust0.x, yearplace::floor(cust0.x, cust0.z), cust0.z};
    const city::Act b_act = walking ? city::ActWalk : cyc < 17.f ? city::ActWriteDown : city::ActTalkRelaxed;
    s.person("youngman", 7801, boy, walking ? byaw : toward(boy, cust), b_act, 0, walked);
    s.person("oldman", 7802, cust, toward(cust, boy), walking ? city::ActWait : cyc < 18.f ? city::ActListen : city::ActNod);
}

void moment_workmen_tea(Stage& s, V3 o, float t) {
    // 9. Two council workmen on a steaming tea break beside cones & trestle (Station Parade, 32 s cycle).
    const float cyc = std::fmod(t, 32.f);
    const V3 tbl{o.x, yearplace::floor(o.x, o.z), o.z};
    s.add(TRESTLE, tbl, ry(.2f), 0x8A7656);
    // Red thermos flask & blue biscuit tin resting on the trestle (y = 0.78 m = 338 units).
    s.pole(tbl + V3{-95, 342, 20}, tbl + V3{-95, 465, 20}, 20, 0xB82A24);
    s.add(BALL, tbl + V3{-95, 472, 20}, scale(21, 14, 21), 0xE6E2D6);
    s.add(BOX, tbl + V3{125, 375, -15}, ry(.3f) * scale(105, 62, 105), 0x28568C);
    for (float sx : {-520.f, 520.f}) {
        const V3 c0 = o + V3{sx, 0, 380};
        s.add(CONE, {c0.x, yearplace::floor(c0.x, c0.z), c0.z});
    }
    const V3 b0 = o + V3{0, 0, -420};
    s.add(BARRIER, {b0.x, yearplace::floor(b0.x, b0.z), b0.z}, ry(.2f) * scale(.88f));

    const V3 w10 = o + V3{-390, 0, -110}, w20 = o + V3{390, 0, -90};
    const V3 w1{w10.x, yearplace::floor(w10.x, w10.z), w10.z}, w2{w20.x, yearplace::floor(w20.x, w20.z), w20.z};
    const city::Act a1 = cyc < 10.f ? city::ActDrink : cyc < 19.f ? city::ActTalkRelaxed : cyc < 25.f ? city::ActLaughLow : city::ActStretch;
    const city::Act a2 = cyc < 8.f ? city::ActTalkRelaxed : cyc < 18.f ? city::ActDrink : cyc < 26.f ? city::ActListen : city::ActWatch;
    s.person("man", 7901, w1, toward(w1, w2), a1, a1 == city::ActDrink ? city::PersonMug : 0);
    s.person("oldman", 7902, w2, toward(w2, w1), a2, a2 == city::ActDrink ? city::PersonMug : 0);
}

void moment_wedding_photos(Stage& s, V3 o, float t) {
    // 10. Weekend wedding couple & photographer outside the Minster (42 s cycle).
    const float cyc = std::fmod(t, 42.f);
    const V3 br0 = o + V3{-135, 0, 0}, gr0 = o + V3{135, 0, 0}, ph0 = o + V3{0, 0, 1180};
    const V3 br{br0.x, yearplace::floor(br0.x, br0.z), br0.z};
    const V3 gr{gr0.x, yearplace::floor(gr0.x, gr0.z), gr0.z};
    const V3 ph{ph0.x, yearplace::floor(ph0.x, ph0.z), ph0.z};
    const V3 g10 = o + V3{-620, 0, 320}, g20 = o + V3{620, 0, 320};
    const V3 g1{g10.x, yearplace::floor(g10.x, g10.z), g10.z}, g2{g20.x, yearplace::floor(g20.x, g20.z), g20.z};

    // Bouquet held at waist height by the bride.
    s.add(BUNCH, br + V3{25, 395, 115}, rx(.55f) * scale(.82f), 0xFFF6E8);
    const bool flash = (cyc > 11.0f && cyc < 11.30f) || (cyc > 26.0f && cyc < 26.30f);
    if (flash) s.light(ph + V3{0, 560, -140}, 850, 0xFFF8E8, 2.2f, 120000);

    const city::Act c_act = cyc < 14.f ? city::ActStand : cyc < 22.f ? city::ActLaughLow : cyc < 32.f ? city::ActWave : city::ActStand;
    const city::Act p_act = (cyc > 8.f && cyc < 14.f) || (cyc > 23.f && cyc < 29.f) ? city::ActPhoto : cyc < 23.f ? city::ActMoveOn : city::ActTalkRelaxed;
    const city::Act g_act = (cyc > 11.5f && cyc < 17.f) || (cyc > 26.5f && cyc < 33.f) ? city::ActClap : city::ActCheer;
    s.person("youngwoman", 7951, br, toward(br, ph), c_act);
    s.person("youngman", 7952, gr, toward(gr, ph), c_act == city::ActWave ? city::ActLaughLow : c_act);
    s.person("man", 7953, ph, toward(ph, o), p_act);
    s.person("oldwoman", 7954, g1, toward(g1, o), g_act);
    s.person("oldman", 7955, g2, toward(g2, o), g_act);
}

void street_moments(Stage& s) {
    if (s.b) return;                                       // all ten moments animate live every picture
    struct MomentDef {
        float u, v;
        float h0, h1;
        bool mon_sat, mon_fri, weekend, dry_only, calm_only;
        void (*fn)(Stage&, V3, float);
    };
    static constexpr MomentDef kMoments[10] = {
        {217.0f, 292.0f,  8.5f, 17.5f, true,  false, false, true,  false, moment_wardrobe},
        {244.25f,312.27f, 9.0f, 18.5f, false, false, false, false, true,  moment_balloon_tree},
        {188.0f, 287.0f,  8.5f, 17.5f, true,  false, false, false, false, moment_dropped_oranges},
        {200.0f, 336.0f, 10.0f, 17.5f, false, false, false, true,  false, moment_chalk_artist},
        {260.0f, 255.0f,  8.5f, 17.5f, false, true,  false, true,  false, moment_scattered_papers},
        {201.0f, 326.0f,  9.0f, 17.5f, false, false, false, false, false, moment_dog_tugging},
        {335.5f,  96.0f,  9.5f, 18.0f, false, false, false, true,  false, moment_map_debate},
        {202.0f, 283.0f,  7.5f, 13.5f, true,  false, false, false, false, moment_barrow_boy},
        {272.0f, 255.0f,  8.5f, 16.5f, false, true,  false, false, false, moment_workmen_tea},
        {175.0f, 264.0f, 10.5f, 17.0f, false, false, true,  true,  false, moment_wedding_photos},
    };
    // Pick at most the two closest active moments within sight (<= 85 blocks) - never more than two within sight at once.
    int pick[2] = {-1, -1};
    float best[2] = {85.f, 85.f};
    for (int i = 0; i < 10; ++i) {
        const auto& m = kMoments[i];
        if (!s.between(m.h0, m.h1)) continue;
        if (m.mon_sat && s.week > 5) continue;
        if (m.mon_fri && s.week > 4) continue;
        if (m.weekend && s.week < 5) continue;
        if (m.dry_only && s.rain > .15f) continue;
        if (m.calm_only && s.wind > .72f) continue;
        const float d = s.far_(m.u, m.v);
        if (d < best[0]) { best[1] = best[0]; pick[1] = pick[0]; best[0] = d; pick[0] = i; }
        else if (d < best[1]) { best[1] = d; pick[1] = i; }
    }
    const float t = float(std::fmod(s.t, 3600.0));
    for (int k = 0; k < 2; ++k) {
        if (pick[k] < 0) continue;
        const auto& m = kMoments[pick[k]];
        m.fn(s, s.at(m.u, m.v), t);
    }
}

} // namespace
