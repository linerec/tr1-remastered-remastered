// Lara in the live level's films, for the stage server (stage.h, rig.h).
#include "rig.h"
#include "stage.h"

namespace stage {
static bool ready = false;
bool lara_open(const std::wstring& data, const std::wstring& films_, std::string& why) {
    try { base = data; fit = films_; init(); ready = true; } catch (const std::exception& e) { why = e.what(); }
    return ready;
}
int lara_state(int move) {
    if (!ready) return -1;
    const size_t a = size_t(filmgame::at<uint16_t>(bank.raw, bank.from[6] + 18 * her_row + 16)) + size_t(move);
    return move < 0 || a >= bank.count[0] ? -1 : filmgame::at<int16_t>(bank.raw, bank.from[0] + 32 * a + 6);
}
// What wristOffset (src/prop_runtime.inl) finds: how far her palm is from where it was when the receiver was fitted, and how it has turned.
static Body last;
static bool palm(const Body& b, V& result, props::Fit& fit) {
    const int clip = lara.find("stage.phone");
    if (clip < 0) return false;
    vector<Row> a;
    lara.pose(clip, 0, 0, a);
    const auto turned = [&](int k) { return flip(axes(matrix(a[size_t(k) + 1]))); };
    V at = flip(point(matrix(a[1]))) * 434;
    Mat then = turned(0);
    for (int k : {7, 8, 9, 10}) { const auto r = lara.bone[size_t(k) + 1].rest; at = at + then * V{r[0] * 434, -r[1] * 434, r[2] * 434}; then = then * turned(k); }
    const V was = at + then * V{0, 42, 0}, delta = b.j[10].p + b.j[10].r * V{0, 42, 0} - was;
    if (norm(delta) > 390 && !b.phone.held) return false;
    const Mat in = room(b.yaw);
    result = in * delta;
    fit.handle = in * (b.j[10].p + b.j[10].r * filmstudy::pad);
    fit.palm = in * was;
    fit.turn = in * (b.j[10].r * then.inv()) * in.inv();
    fit.ear = in * (b.j[14].r * (turned(0) * turned(7) * turned(14)).inv()) * V{1, 0, 0};
    return true;
}
void lara_things(float hour, bool there) {
    static propfx::Cable cord, hall;
    Body none{};
    const Body& b = there ? last : none;
    filmstudy::current() = b.phone;
    props::Scene scene;
    V offset{};
    props::Fit fit{};
    const float hold = float(b.phone.held);
    const bool fitted = hold > 0 && palm(b, offset, fit);
    // One cord is all a scene has: that of the telephone the lens is nearer to.
    const float x = 58368 + eye[0] * 434, z = 40960 + eye[2] * 434;
    if (std::hypot(x - furniture::kDeskX, z - furniture::kDeskZ) < 8600) {
        scene.writingDesk(cord, hold, b.feet, b.yaw, false, 0, fitted ? &offset : nullptr, fitted ? &fit : nullptr);
    } else {
        scene.telephone(hall, {58262, doors::kTableTop, 42600}, -1.f, {doors::kTableX - .5f * doors::kTableDeep, doors::kTableTop - 4, .5f * (doors::kTableZ0 + doors::kTableZ1)}, .5f * doors::kTableDeep,
                        .5f * (doors::kTableZ1 - doors::kTableZ0), 0, {}, 0, nullptr);
        scene.hallPost({post::kTable[0], post::kTable[1] - post::kHigh, post::kTable[2]}, {post::kTable[0], post::kTable[1], post::kTable[2] + 205}, true, nullptr, nullptr, 0);
    }
    scene.phoneGrip = 0;
    scene.towerClock(hour);
    props::channel().publish(scene);
}
bool lara_home(const films::Shot& s, float ms, const films::Pose& at, const std::string& wears, Hers& out) {
    if (!ready) return false;
    // What rests on something finds its place in the course of the shot: from the shot's beginning, or on from the picture before.
    static filmcontact::Rest rest;
    static const films::Shot* of = nullptr;
    static float till = 0;
    static int line = -1, total = -1;                                      // one and the same Shot may carry another shot each time
    if (of != &s || line != s.line || total != int(s.total) || ms < till || ms > till + 400) { rest = {}; of = &s; line = s.line; total = int(s.total); till = 0; }
    StageCue way;
    way.slate = s.number; way.duration = s.total;
    for (const auto& q : s.paths) if (q.who == "lara" && q.in.empty()) for (const auto& m : q.at) way.path.push_back({int(m.f * float(s.total)), (58368 + m.p[0] * 434.) / 1024, (40960 + m.p[2] * 434.) / 1024, m.yaw});
    const auto play = films::playing(s, "lara", ms);
    Body b{};
    const auto go = [&](float t) {
        const Stroll walk = films::playing(s, "lara", t).now ? Stroll{} : stroll({way}, 0, int(t));
        films::Pose p = at;
        if (t != ms) { p = films::place(s, "lara", t); p.p[1] = at.p[1]; }
        if (walk.on) { p.p[0] = float((walk.x * 1024 - 58368) / 434); p.p[2] = float((walk.z * 1024 - 40960) / 434); }
        b = body(s, t, true, rest, p, walk, wears);
    };
    if (play.now) for (float t = till; t < ms; t += 1000.f / 30) go(t);
    go(ms);
    till = ms;
    last = b;
    out.there = true;
    for (int k = 0; k < 15; ++k) {
        const auto& j = b.j[k];
        const M34 m = {{{j.r.x.x, -j.r.y.x, j.r.z.x, j.p.x / 434}, {-j.r.x.y, j.r.y.y, -j.r.z.y, -j.p.y / 434}, {j.r.x.z, -j.r.y.z, j.r.z.z, j.p.z / 434}}};
        out.bone[k + 1] = m;
    }
    out.face = b.face;
    return true;
}
}
