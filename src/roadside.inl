// Whoever stands beside a car that has broken down by itself (city_traffic.cpp) can be spoken to: E beside him is a word with him and never his
// car. No story, no choice: he says how it is, and next time something else. Read on the screen; nobody has recorded it. Inside quest.cpp,
// simulation thread only.
namespace roadside {
struct Said { const wchar_t *en, *ko; };
constexpr Said kSaid[] = {
    {L"It's quite all right. It does this. I give it ten minutes and an apology.", L"\uad1c\ucc2e\uc544\uc694. \uc6d0\ub798 \uc774\ub798\uc694. \uc2ed \ubd84\ucbe4 \ub450\uace0 \uc0ac\uacfc\ud558\uba74 \uac00\uc694."},
    {L"Somebody's coming. They said an hour. That was an hour ago.", L"\uc815\ube44\uc18c\uc5d0\uc11c \uc628\ub300\uc694. \ud55c \uc2dc\uac04 \uac78\ub9b0\ub2e4\ub354\ub2c8, \uadf8\uac8c \ud55c \uc2dc\uac04 \uc804\uc774\uc5d0\uc694."},
    {L"I've opened the bonnet. That's as far as I know how to go.", L"\ubcf4\ub2db\uc740 \uc5f4\uc5c8\uc5b4\uc694. \uc81c\uac00 \uc544\ub294 \uac74 \uc5ec\uae30\uae4c\uc9c0\uc608\uc694."},
    {L"You wouldn't know anything about engines? No. One hopes, that's all.", L"\ud639\uc2dc \uc5d4\uc9c4 \uc880 \uc544\uc138\uc694? \uc544\ub2c8\uc2dc\uad6c\ub098. \uadf8\ub0e5 \uc5ec\ucb64\ubd24\uc5b4\uc694."},
    {L"Mind the traffic, it doesn't mind you.", L"\ucc28 \uc870\uc2ec\ud558\uc138\uc694. \uadf8\ucabd\uc740 \uc870\uc2ec \uc548 \ud558\ub2c8\uae4c\uc694."},
    {L"My brother-in-law sold it to me. We used to speak.", L"\ub9e4\ud615\ud55c\ud14c \uc0b0 \ucc28\uc608\uc694. \uc804\uc5d0\ub294 \ub9d0\ub3c4 \uc11e\uace0 \uc9c0\ub0c8\uc5b4\uc694."},
};
constexpr int kKey = 3000900;
int with = -1, until = 0, now = 0;
unsigned word = 0;
std::wstring shown;
void wipe() {
    if (!shown.empty() && !wcscmp(g_ui.ambient, shown.c_str())) { g_ui.ambient[0] = g_ui.resident[0] = 0; ui_dirty(); }
    shown.clear();
    with = -1;
}
// true: he is before her, and the key is his.
bool offered(uint8_t* lara, bool act, std::wstring& prompt) {
    ++now;
    const bool ko = quest_in_korean();
    const auto p = street_pose(lara);
    city::Troubled q;
    const bool there = city::life_troubled(p.x, p.z, 2.6f, q) && std::fabs(q.y - p.y) < 700;
    if (with >= 0) {
        if (now >= until || !there || q.id != with) wipe();
        else city::life_troubled_hold(with);
    }
    if (!there) return false;
    const float off = actkey::off_by(p.yaw, q.x - p.x, q.z - p.z), metres = std::hypot(q.x - p.x, q.z - p.z) / 434.f;
    if (metres < 1.7f) actkey::claim(actkey::Story, kKey, off, metres, actkey::Marked, true);         // this near, his car is not hers to try
    else actkey::claim(actkey::Story, kKey, off, metres, actkey::Facing, true);
    if (!actkey::mine(actkey::Story, kKey)) return false;
    city::life_troubled_hold(q.id);
    prompt = ko ? L"\ub9d0 \uac78\uae30" : L"Talk";
    if (act) {
        const Said& s = kSaid[(unsigned(q.id) * 2654435761u + word++) % (sizeof kSaid / sizeof *kSaid)];
        shown = ko ? s.ko : s.en;
        set_wstr(g_ui.resident, 48, std::wstring());
        set_wstr(g_ui.ambient, 192, shown);
        ui_dirty();
        with = q.id;
        until = now + errand::reading(shown.size(), ko);
    }
    return true;
}
} // namespace roadside
