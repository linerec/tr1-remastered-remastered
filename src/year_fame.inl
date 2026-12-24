// What of Lara's fame hangs in windows and stands before shops (included by year_things.inl; the words are exploits.txt's,
// and only of what she has finished: city_fame.h).
const wchar_t* keep_text(const std::wstring& t) {            // for as long as the program runs: a board is read long after it was put out
    static std::set<std::wstring> pool;
    return pool.insert(t).first->c_str();
}
std::wstring in_lines(const std::wstring& t, size_t wide, const wchar_t* before) {        // into lines for a bill
    std::wstring out, row;
    for (size_t i = 0; i <= t.size();) {
        size_t k = t.find(L' ', i);
        if (k == std::wstring::npos) k = t.size();
        const std::wstring word = t.substr(i, k - i);
        if (!row.empty() && row.size() + 1 + word.size() > wide) { out += (out.empty() ? L"" : L"|") + (before + row); row.clear(); }
        row += (row.empty() ? L"" : L" ") + word;
        i = k + 1;
    }
    return out + (out.empty() ? L"" : L"|") + before + row;
}
void croft_board(Stage& s, V3 p, float yaw, int style, const std::wstring& text, const std::wstring& ko) { a_board(s, p, yaw, style, keep_text(text), keep_text(ko)); }
bool still_days(const Stage& s) { return s.day >= on(8, 31) && s.day <= on(9, 6); }
void her_bills(Stage& s) {                                 // the paper's bills before the tobacconists, on the morning of it
    if (!s.b || still_days(s)) return;
    fame::Story news[4];
    const int n = fame::stories(s.day, s.hour, news, 4);
    if (n && news[0].stage == fame::FrontPage && s.between(5.5f, 19.f)) {
        const int c = news[0].chapter;
        const std::wstring text = L"KINGSMERE COURIER|" + in_lines(fame::print(c, fame::Headline, 0, false), 13, L"*"), ko = L"\ud0b9\uc2a4\ubbf8\uc5b4 \ucfe0\ub9ac\uc5b4: " + fame::print(c, fame::Headline, 0, true);
        for (const auto& w : {V3{193, 0, 326}, V3{154, 0, 300}, V3{124, 0, 282}, V3{301, 0, 354}, V3{230, 0, 177}}) if (const auto* k = yearplace::named(yearplace::TOBACCONIST, w.x, w.z); k && s.far_(k->x / B, k->z / B) < 80) {
            const V3 q = on_face(*k, 760, 0, 430);
            croft_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, k->yaw, 5, text, ko);
        }
    }
}
void her_name(Stage& s) {
    if (!s.b || still_days(s) || !fame::finished(fame::Before)) return;
    fame::Story news[4];
    const int n = fame::stories(s.day, s.hour, news, 4);
    // ---- the bookshop: her two books always, and for a while what goes with the news
    if (const auto* k = yearplace::named(yearplace::BOOKS, float(s.ex / B), float(s.ez / B)); k && s.far_(k->x / B, k->z / B) < 80) {
        int c = fame::Before;
        for (int i = n - 1; i >= 0; --i) if (news[i].stage >= fame::Talk) c = news[i].chapter;
        const std::wstring card = fame::print(c, fame::Card, 0, false);
        const float sill = k->module == 37 ? 385.f : 205.f;           // the timber front's is higher
        on_wall(s, *k, 500, sill + 330, 300, 290, 1, keep_text(in_lines(card, 22, L"")), -13, keep_text(fame::print(c, fame::Card, 0, true)));
        for (int i = 0; i < 6; ++i) {
            static const float x[6] = {-600, -465, -212, -77, 58, 193};      // clear of the bars
            const V3 p = on_face(*k, x[i], sill + 6, -13);
            if (Item* q = s.add(SHEET, p + V3{0, 92, 0}, face(k->yaw) * scale(118, 176, 1), 0xFFFFFF, pic(i % 2 ? "her_post" : "her_bell", 200, 300, [=](paint::Canvas& w) { paint::her_book(w, i % 2); }))) q->glow = s.lamps > .2f ? .5f : .08f;
        }
    }
    // ---- where the paper is printed: what they have cut out of it and kept
    if (const auto* k = yearplace::named(yearplace::PRESS, float(s.ex / B), float(s.ez / B)); k && s.far_(k->x / B, k->z / B) < 80) {
        on_wall(s, *k, 0, 1010, 620, 150, 7, L"*The Kingsmere Courier|_printed here, at night", -13, L"\ud0b9\uc2a4\ubbf8\uc5b4 \ucfe0\ub9ac\uc5b4, \ubc24\ub9c8\ub2e4 \uc5ec\uae30\uc11c \ucc0d\uc2b5\ub2c8\ub2e4");
        std::vector<std::pair<std::wstring, std::wstring>> cut;
        for (int i = 0; i < 3; ++i) cut.push_back({fame::print(fame::Before, fame::Cutting, i, false), fame::print(fame::Before, fame::Cutting, i, true)});
        for (int c = 0; c < fame::Before; ++c) if (fame::finished(fame::Chapter(c))) { bool fresh = false; for (int i = 0; i < n; ++i) fresh = fresh || (news[i].chapter == c && news[i].stage < fame::Talk); if (!fresh) cut.push_back({fame::print(c, fame::Headline, 0, false), fame::print(c, fame::Headline, 0, true)}); }
        const size_t from = cut.size() > 5 ? cut.size() - 5 : 0;
        for (size_t i = from; i < cut.size(); ++i) if (!cut[i].first.empty()) {
            const int at = int(i - from);
            on_wall(s, *k, -528.f + 264.f * float(at), 740, 200, 226, 0, keep_text(in_lines(cut[i].first, 12, L"")), -13, keep_text(cut[i].second));
        }
    }
    // ---- the sea front, once everybody knows the face
    if (fame::step() >= 4 && s.far_(331, 74.4f) < 90) croft_board(s, s.at(331, 74.4f), kPi, 4, L"*WAXWORKS|new this|winter:|*YOU KNOW|*WHO", L"\ubc00\ub78d \uc778\ud615\uad00. \uc62c\uaca8\uc6b8 \uc2e0\uc791: \ub204\uad70\uc9c0 \uc544\uc2dc\uc8e0");
}
void her_on_the_news(Stage& s) {                           // half past six: whoever is passing the radio shop
    if (!s.between(18.5f, 19.f)) return;
    fame::Story f;
    if (!fame::stories(s.day, s.hour, &f, 1) || f.stage > fame::FrontPage) return;
    if (const auto* c = purbright()) in_the_window(s, *c, 4, 6, 15, 5200);
}
