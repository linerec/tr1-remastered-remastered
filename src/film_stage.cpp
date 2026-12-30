// See film_stage.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "film_stage.h"
#include "hill.h" // JOY grid
#include "year.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>

#include "city_data.h"
#include "city_people.h"
#include "film_acts.inl"
#include "film_gl.h"
#include "film_cast.h"
#include "home_daylight.h"
#include "sky_atmo.h"

namespace trmod {
void log(const char* fmt, ...);
namespace filmstage {
namespace {
struct SetInfo {                                                   // what is known of a set without the card
    std::map<std::string, std::array<float, 4>> marks;
    std::vector<std::string> lamps;                                // their names, in the file's order
    float x0 = 0, z0 = 0, step = 1;
    int nx = 0, nz = 0;
    std::vector<float> high;
    bool there = false;
};
std::wstring g_root;
std::mutex g_gate;
std::map<std::string, std::shared_ptr<SetInfo>> g_sets;
std::string g_open;
int g_quality = 3;                                                 // the player's setting for pictures
std::map<std::string, int> g_stages;                              // what is open, and where: 0 the town itself, which is on the card already
int g_slot = 1;                                                    // where the open set lies: 1 a file of its own, 0 the town itself, which is on the card already
double g_at[3] = {};
constexpr float kInSet[3] = {kHalf, 0, kHalf};
float g_base_at[3] = {kHalf, 0, kHalf};
Standing g_standing = nullptr;

std::wstring wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
bool plain(const std::string& s) { for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false; return !s.empty(); }
bool whole(const std::wstring& path, std::vector<char>& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    _fseeki64(f, 0, SEEK_END);
    const long long n = _ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    out.resize(n > 0 && n < 1ll << 28 ? size_t(n) : 0);
    const bool ok = !out.empty() && fread(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    return ok;
}
// One section of a set's file, without reading the rest.
bool section_of(const std::wstring& path, const char* tag, std::vector<char>& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    char head[32];
    bool ok = fread(head, 1, 32, f) == 32 && !memcmp(head, "TRCITY01", 8);
    uint32_t n = 0;
    memcpy(&n, head + 8, 4);
    bool got = false;
    for (uint32_t i = 0; ok && i < n && n < 120; ++i) {
        city::File::Section s;
        ok = fread(&s, sizeof s, 1, f) == 1;
        if (!ok || memcmp(s.tag, tag, 4) || s.size > 1u << 28) continue;
        out.resize(size_t(s.size));
        got = !_fseeki64(f, int64_t(s.at), SEEK_SET) && fread(out.data(), 1, out.size(), f) == out.size();
        break;
    }
    fclose(f);
    return got;
}
std::shared_ptr<SetInfo> info(const std::string& set) {
    const std::lock_guard<std::mutex> hold(g_gate);
    auto& p = g_sets[set];
    if (p) return p;
    p = std::make_shared<SetInfo>();
    if (!plain(set) || g_root.empty()) return p;
    const std::wstring folder = g_root + L"\\sets\\" + wide(set);
    std::vector<char> b;
    if (section_of(folder + L"\\city.trc", "FGRD", b) && b.size() >= 32) {
        float h[8];
        memcpy(h, b.data(), sizeof h);
        const size_t n = size_t(h[3]) * size_t(h[4]);
        if (b.size() == 32 + 4 * n && h[3] >= 2 && h[4] >= 2 && h[2] > 0) {
            p->x0 = h[0]; p->z0 = h[1]; p->step = h[2]; p->nx = int(h[3]); p->nz = int(h[4]);
            p->high.resize(n);
            memcpy(p->high.data(), b.data() + 32, 4 * n);
            p->there = true;
        }
    }
    if (!p->there && set == "kingsmere") {                          // the town's own heights, every half block
        std::wstring file = folder + L"\\city.trc";
        if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) file = g_root + L"\\..\\trr_city\\city.trc";
        if (section_of(file, "HGHT", b)) {
            const int side = int(std::lround(std::sqrt(double(b.size() / 2))));
            if (side > 2 && size_t(side) * side * 2 == b.size()) {
                p->x0 = p->z0 = -kHalf / kMetre; p->step = 512.f / kMetre; p->nx = p->nz = side;
                p->high.resize(size_t(side) * side);
                for (size_t i = 0; i < p->high.size(); ++i) { int16_t h; memcpy(&h, b.data() + 2 * i, 2); p->high[i] = h / kMetre; }
                Hill hill;
                if (section_of(file,"HILL",b) && hill.load(b.data(),b.size(),(side-1)/2))
                    for (int i=0;i<hill.nu;++i) for (int j=0;j<hill.nv;++j)
                        p->high[(i+hill.u0)*side+j+hill.v0]=hill.samples[i*hill.nv+j]/kMetre;
                p->there = true;
            }
        }
    }
    if (section_of(folder + L"\\city.trc", "LNAM", b))
        for (size_t at = 0; at < b.size();) { const size_t l = strnlen(b.data() + at, b.size() - at); p->lamps.push_back(std::string(b.data() + at, l)); at += l + 1; }
    if (section_of(folder + L"\\city.trc", "MRKS", b)) {              // name\0 and four floats, again and again
        for (size_t at = 0; at < b.size();) {
            const size_t l = strnlen(b.data() + at, b.size() - at);
            if (at + l + 17 > b.size()) break;
            std::array<float, 4> v;
            memcpy(v.data(), b.data() + at + l + 1, 16);
            p->marks[std::string(b.data() + at, l)] = v;
            at += l + 17;
        }
    }
    return p;
}
int index_of(const char* const* list, size_t n, const std::string& s) { for (size_t i = 0; i < n; ++i) if (s == list[i]) return int(i); return -1; }

// The expressions of the reel, as a crowd figure's face knows them.
struct Mood { const char* name; uint8_t mien, felt; };
const Mood kMoods[] = {{"rest", city::MienPlain, 0}, {"distant", city::MienThought, 120}, {"dismiss", city::MienDisgust, 60}, {"doubt", city::MienThought, 200}, {"glance", city::MienPlain, 0},
    {"attend", city::MienThought, 90}, {"engage", city::MienPolite, 120}, {"consider", city::MienThought, 180}, {"grin", city::MienJoy, 200}, {"read", city::MienThought, 120}, {"verify", city::MienTight, 120},
    {"flat", city::MienTight, 160}, {"accuse", city::MienAnger, 150}, {"stung", city::MienPain, 130}, {"irked", city::MienAnger, 90}, {"amused", city::MienJoy, 110}, {"drift", city::MienSorrow, 70},
    {"register", city::MienSurprise, 90}, {"intent", city::MienTight, 110}, {"inquiry", city::MienThought, 140}, {"smirk", city::MienPride, 130}, {"beam", city::MienJoy, 255}, {"wince", city::MienPain, 200},
    {"puzzle", city::MienSurprise, 120}};

// Motions made for one film: models\\NAME.ppl, lent to the people of the town while it plays (city_people.h). Until a clip is
// there, the nearest thing the crowd does stands in for it.
const char* const kFilmActs[] = {"film_lid", "film_situp", "film_rise", "film_stepout", "film_walk", "film_look_up", "film_turn_look", "film_kneel_hand"};
const char* const kLike[] = {"stand", "get_up", "get_up", "stand", "walk", "look_up", "look_round", "kneel"};
std::mutex g_motions_gate;
std::string g_motions;                                                  // of which film
bool g_motions_new = false;
void lend_motions() {
    std::string name;
    {
        const std::lock_guard<std::mutex> hold(g_motions_gate);
        if (!g_motions_new) return;
        g_motions_new = false;
        name = g_motions;
    }
    std::vector<char> all;
    FILE* f = nullptr;
    if (plain(name) && !_wfopen_s(&f, (g_root + L"\\models\\" + wide(name) + L".ppl").c_str(), L"rb") && f) {
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0 && size < 4 << 20) { all.resize(size_t(size)); if (fread(all.data(), 1, all.size(), f) != all.size()) all.clear(); }
        fclose(f);
    }
    const bool lent = !all.empty() && city::people_lend(all.data(), all.size());
    if (!lent) city::people_lend(nullptr, 0);
    if (!all.empty()) log("film: %s: its own motions %s", name.c_str(), lent ? "are there" : "are not such a file");
}
int act_of(unsigned look, const std::string& name) {
    (void)look;
    const int own = city::people_lent(name.c_str());
    if (own >= 0) return own;
    int k = index_of(kActs, _countof(kActs), name);
    if (k >= 0) return k;
    k = index_of(kFilmActs, _countof(kFilmActs), name);
    static std::map<std::string, bool> told;
    if (k >= 0) {
        if (!told[name] && city::people_ready()) { told[name] = true; log("film: the motion %s is missing (models\\*.ppl): \"%s\" stands in", name.c_str(), kLike[k]); }
        return index_of(kActs, _countof(kActs), kLike[k]);
    }
    if (!told[name]) { told[name] = true; log("film: people have no act %s", name.c_str()); }
    return 0;
}
void people(const Scene& s) {
    static std::vector<city::Person> list;
    list.clear();
    if (city::people_ready()) lend_motions();
    // Behind a cut nobody comes out of what he did before it.
    static int cut = -1;
    if (cut != s.shot->number) { cut = s.shot->number; city::people(nullptr, 0, 1.f); city::people(nullptr, 0, 1.f); }
    if (city::people_ready() && s.cast) for (const films::Cast& c : *s.cast) {
        if (c.kind != "person" || !films::shown(*s.shot, c.id, s.ms)) continue;
        const films::Pose at = pose(s, c.id);
        if (!at.there) continue;
        city::Person p = {};
        p.look = uint16_t(city::people_look(c.model.c_str(), c.seed));
        p.wears = city::people_wears(p.look, c.seed);
        const films::Playing play = films::playing(*s.shot, c.id, s.ms);
        const auto number = [&](const films::Act* a) { return a ? act_of(p.look, a->clip) : at.speed > .05f ? int(city::ActWalk) : int(city::ActStand); };
        city::PersonState& n = p.now;
        n.act = uint8_t(number(play.now));
        n.since = play.now ? play.at : s.ms * .001f + 5;
        for (int k = 0; k < 3; ++k) n.p[k] = at.p[k] * kMetre + g_base_at[k];
        n.yaw = at.yaw * .01745329f;
        // A clip with a way of its own goes it from where he was set down; a path says itself where he is.
        bool led = false;
        for (const films::Path& q : s.shot->paths) led = led || (q.who == c.id && q.at.size() > 1);
        if (!led && n.act >= int(city::kActs)) {
            const city::Went w = city::people_went(p.look, city::Act(n.act), n.since);
            const float si = std::sin(n.yaw), co = std::cos(n.yaw);
            n.p[0] += (w.ahead * si + w.right * co) * kMetre;
            // Uphill and downhill, if the script has set him down on the ground and not at a height of its own.
            bool loose = !at_home(*s.shot) && !g_open.empty();
            for (const films::Path& q : s.shot->paths) if (q.who == c.id) for (const films::Mark& m : q.at) loose = loose && !m.exact && q.in.empty();
            const float x0 = at.p[0], z0 = at.p[2], x1 = x0 + w.ahead * si + w.right * co, z1 = z0 + w.ahead * co - w.right * si;
            if (loose) n.p[1] += (ground(s.shot->set, x1, z1) - ground(s.shot->set, x0, z0)) * kMetre;
            n.p[2] += (w.ahead * co - w.right * si) * kMetre;
            n.yaw += w.turn;
        }
        n.walked = at.walked + float(c.seed % 17) * .07f;
        const int manner = c.more.empty() ? 0 : index_of(kManners, _countof(kManners), c.more);
        n.manner = uint8_t((std::max)(0, manner));
        const float t = films::clamp01(s.ms / float(s.shot->total));
        for (const films::Face& f : s.shot->faces) if (f.who == c.id && f.f <= t) for (const Mood& m : kMoods) if (f.face == m.name) { n.mien = m.mien; n.felt = uint8_t(m.felt * films::clamp01(f.much)); }
        for (const films::Look& l : s.shot->looks) {
            if (l.who != c.id || float(l.at) > s.ms || l.target == "ahead") continue;
            float q[3] = {l.p[0], l.p[1], l.p[2]};
            if (!l.point) {
                if (l.target == "lens") { const films::View v = camera(s); memcpy(q, v.eye, sizeof q); }
                else { const films::Pose o = pose(s, l.target); for (int k = 0; k < 3; ++k) q[k] = o.p[k]; q[1] += 1.6f; }
            }
            n.flags |= city::PersonLooks;
            for (int k = 0; k < 3; ++k) n.look[k] = q[k] * kMetre + g_base_at[k];
        }
        for (size_t i = 0; i < s.shot->lines.size(); ++i)
            if (!s.shot->lines[i].thought && s.shot->lines[i].who == c.id && s.ms >= float(s.shot->begin[i]) && s.ms < float(s.shot->begin[i] + s.shot->lasts[i] - 200)) n.flags |= city::PersonSpeaks;
        p.was = n;
        p.before = play.was ? uint8_t(number(play.was)) : n.act;
        p.before_manner = n.manner;
        list.push_back(p);
    }
    city::people(list.data(), unsigned(list.size()), 1.f);
}
void things(const Scene& s) {
    static std::vector<city::Moving> list;
    list.clear();
    if (s.cast) for (const films::Cast& c : *s.cast) {
        if (c.kind != "city" || !films::shown(*s.shot, c.id, s.ms)) continue;
        const films::Pose at = pose(s, c.id);
        const int k = city::prop(c.model.c_str());
        if (!at.there || k < 0) continue;
        city::Moving m = {};
        for (int i = 0; i < 3; ++i) m.p[i] = at.p[i] * kMetre + g_base_at[i];
        // as modelled the front looks south; yaw 0 is north
        const float a = (at.yaw + 180.f) * .01745329f * .5f;
        m.q[1] = std::sin(a); m.q[3] = std::cos(a);                            // (from north to east, as everybody's yaw)
        m.mesh = uint32_t(k); m.tint = 0xFFFFFFFFu; m.seed = c.seed * 7919u; m.scale = 1;
        list.push_back(m);
    }
    city::move(list.data(), unsigned(list.size()));
}
}   // namespace

void root(const wchar_t* folder) { const std::lock_guard<std::mutex> hold(g_gate); g_root = folder; g_sets.clear(); }
bool mark(const std::string& set, const std::string& name, float* v) {
    const auto p = info(set);
    const auto i = p->marks.find(name);
    if (i == p->marks.end()) return false;
    memcpy(v, i->second.data(), 16);
    return true;
}
Loud g_loud = nullptr;
void voices(Loud f) { g_loud = f; }
Loud voices() { return g_loud; }
float ground(const std::string& set, float x, float z) {
    const auto p = info(set);
    if (!p->there) return 0;
    const float u = (std::min)((std::max)((x - p->x0) / p->step, 0.f), float(p->nx) - 1.001f), v = (std::min)((std::max)((z - p->z0) / p->step, 0.f), float(p->nz) - 1.001f);
    const int i = int(u), j = int(v);
    const float f = u - i, g = v - j;
    const auto h = [&](int a, int b) { return p->high[size_t(a) * p->nz + b]; };
    return (h(i, j) * (1 - f) + h(i + 1, j) * f) * (1 - g) + (h(i, j + 1) * (1 - f) + h(i + 1, j + 1) * f) * g;
}
const std::string& current() { return g_open; }
// All sets of a film lie on the card together, each in a stage of its own: a cut from one to the other costs nothing.
void close() {
    for (const auto& o : g_stages) {
        const city::Backlot there(o.second);
        if (o.second) city::close();
        else { city::lamps(nullptr, 0); city::look_at(0); }            // the town goes on as it was
    }
    g_stages.clear();
    g_open.clear();
    g_slot = 1;
}
bool open(const std::string& set, city::Loader gl, std::string& why) {
    if (set == g_open) return true;
    if (!plain(set)) { why = "no such set"; return false; }
    const auto on = [&](int slot) {
        g_slot = slot; g_open = set;
        g_at[0] = g_at[1] = g_at[2] = 0;
        if (slot) return true;
        const city::Backlot there(0);
        double o[3];
        city::origin(o);
        g_at[0] = o[0] + kHalf; g_at[1] = o[1]; g_at[2] = o[2] + kHalf;
        return true;
    };
    const auto there = g_stages.find(set);
    if (there != g_stages.end()) return on(there->second);
    const bool town = set == "kingsmere";
    if (town) {                                                        // live at Home it is there and costs nothing
        const city::Backlot live(0);
        if (city::ready()) { g_stages[set] = 0; return on(0); }
    }
    static constexpr int kStages[] = {1, 3, 4, 5, 6};
    int slot = 0;
    for (const int k : kStages) if (!slot && std::none_of(g_stages.begin(), g_stages.end(), [&](const auto& o) { return o.second == k; })) slot = k;
    if (!slot) { close(); slot = 1; }
    MEMORYSTATUSEX m = {sizeof m};
    if (town && GlobalMemoryStatusEx(&m) && m.ullAvailPhys < (1500ull << 20)) { why = "not enough memory for the town just now"; return false; }
    const city::Backlot here(slot);
    const ULONGLONG t = GetTickCount64();
    std::wstring from = g_root + L"\\sets\\" + wide(set);
    if (town && GetFileAttributesW((from + L"\\city.trc").c_str()) == INVALID_FILE_ATTRIBUTES) from = g_root + L"\\..\\trr_city";
    bool there_ = false;
    try { there_ = city::open(from.c_str(), gl, why); } catch (...) { city::close(); throw; }       // (it is not among the stages yet: nobody else would)
    if (!there_) { city::close(); return false; }
    city::place(-kHalf, 0, -kHalf);
    g_stages[set] = slot;
    log("film: set %s on the card in %llu ms", set.c_str(), GetTickCount64() - t);
    return on(slot);
}
int ahead(city::Loader gl) { const city::Backlot here(1); return city::ahead(gl); }
void place(double x, double y, double z) {
    g_at[0] = x; g_at[1] = y; g_at[2] = z;
    const city::Backlot here(g_slot);
    city::place(float(x) - kHalf, float(y), float(z) - kHalf);
}
void to_level(const float* m, float* level) {
    level[0] = float(g_at[0] + double(m[0]) * kMetre); level[1] = float(g_at[1] - double(m[1]) * kMetre); level[2] = float(g_at[2] + double(m[2]) * kMetre);
}
// One history per grip cue. Ignore the earlier poses requested while
// settling hair. A cut or a hand-off begins with the captured orientation.
static void carry(const Scene& s,const std::string& who,films::Pose& o) {
    if (s.ms<0) return;
    if (!o.turned) {
        const auto yaw=filmcast::place(posture::spin({0,1,0},o.yaw*.01745329f),{});
        for (int i=0;i<3;++i) for (int j=0;j<3;++j) o.m[i][j]=yaw.m[i][j];
        o.turned=true;
    }
    struct Grip { int line=-1, cue=-1; size_t name=0; filmcast::Turn turn; };
    static thread_local Grip grips[32];
    size_t cue=0;
    for (size_t i=0;i<s.shot->holds.size();++i)
        if (s.shot->holds[i].prop==who && s.shot->holds[i].at<=s.ms) cue=i;
    Grip& g=grips[cue%32];
    const size_t name=std::hash<std::string>{}(who);
    if (g.line!=s.shot->line || g.name!=name || g.cue!=int(cue))
        g={s.shot->line,int(cue),name,{}};
    const auto column=[&](int i) { return street::V{o.m[0][i],o.m[1][i],o.m[2][i]}; };
    const float size=street::norm(column(0));
    if (size<.001f) return;
    const street::Mat turn=g.turn.follow(street::basis(column(0),column(1)),s.ms);
    const auto m=filmcast::place(turn,{});
    for (int r=0;r<3;++r) for (int c=0;c<3;++c) o.m[r][c]=m.m[r][c]*size;
    o.yaw=std::atan2(turn.z.x,turn.z.z)*57.29578f;
}
films::Pose pose(const Scene& s, const std::string& who) {
    films::Pose o, q;
    if (who.find('.') != std::string::npos) {
        if (filmgl::stands_in(s, who, o)) return o;
        o = films::Pose();
        return at_home(*s.shot) && g_standing && g_standing(*s.shot, who, s.ms, o) && o.turned ? o : films::Pose();      // the game's own Lara
    }
    const std::string hand = films::in_hand(*s.shot, who, s.ms);
    if (!hand.empty()) {
        o = pose(s, hand);
        if (o.there && o.turned && films::held_level(*s.shot, who, s.ms)) {              // upright; it looks where the fingers point (a hand's own axis runs up the arm)
            const float size = std::sqrt(o.m[0][1] * o.m[0][1] + o.m[1][1] * o.m[1][1] + o.m[2][1] * o.m[2][1]);
            float x = -o.m[0][1], z = -o.m[2][1];
            if (x * x + z * z < .04f * size * size) { x = o.m[0][2]; z = o.m[2][2]; }
            const float a = std::atan2(x, z), sn = std::sin(a) * size, cs = std::cos(a) * size;
            const float m[3][3] = {{cs, 0, sn}, {0, size, 0}, {-sn, 0, cs}};
            memcpy(o.m, m, sizeof m);
            o.yaw = a * 57.29578f;
        }
        if (o.there) { carry(s,who,o); return o; }
        float p[3];                                                    // somebody of the town: about where his hand is
        films::Spot spot;
        const size_t dot = hand.find('.');
        spot.set = true; spot.on = hand.substr(0, dot); spot.part = hand.substr(dot + 1);
        if (filmgl::where(s, spot, p)) { o = pose(s, spot.on); memcpy(o.p, p, sizeof p); o.there = true; carry(s,who,o); return o; }
        return films::Pose();
    }
    if (at_home(*s.shot)) { if (!g_standing || !g_standing(*s.shot, who, s.ms, o)) o = films::place(*s.shot, who, s.ms); }
    else o = films::place(*s.shot, who, s.ms, [&](float x, float z) { return ground(s.shot->set, x, z); });
    if (!o.in.empty() && filmgl::stands_in(s, o.in, q)) {              // he goes with it
        float p[3];
        for (int k = 0; k < 3; ++k) p[k] = q.p[k] + q.m[k][0] * o.p[0] + q.m[k][1] * o.p[1] + q.m[k][2] * o.p[2];
        const float a = o.yaw * .01745329f, sn = std::sin(a), cs = std::cos(a);
        const float turn[3][3] = {{cs, 0, sn}, {0, 1, 0}, {-sn, 0, cs}};
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { o.m[i][j] = 0; for (int k = 0; k < 3; ++k) o.m[i][j] += q.m[i][k] * turn[k][j]; }
        memcpy(o.p, p, sizeof p);
        o.turned = true;
        o.yaw = std::atan2(o.m[0][2], o.m[2][2]) * 57.29578f;
    }
    return o;
}
int slot() { return g_slot; }
void quality(int tier) { g_quality = (std::max)(1, (std::min)(3, tier)); }
int quality() { return g_quality; }
const float* base() { return g_base_at; }
void motions(const std::string& film) { const std::lock_guard<std::mutex> hold(g_motions_gate); g_motions = film; g_motions_new = true; }
void standing(Standing f) { g_standing = f; }
bool at_home(const films::Shot& s) { return s.set.compare(0, 4, "home") == 0; }
films::View camera(const Scene& s) {
    return films::camera(*s.shot, s.ms, [&](const std::string& who) { return pose(s, who); });
}

void air(const films::Shot& s, const Moment* now, double seconds, city::View& v) {
    using A = films::Air;
    float a[A::Values];
    for (int i = 0; i < A::Values; ++i) a[i] = s.air.game && now && !now->told && !(s.air.given >> i & 1u) ? now->v[i] : s.air.v[i];
    const auto l = daylight::sample(int(std::fmod((std::max)(0.f, a[A::Hour]) + 16.f, 24.f) * 5400.f));       // 90 ticks a minute, and they count from 08:00
    v.seconds = seconds;
    v.hour = a[A::Hour]; v.night = l.night; v.amber = l.amber; v.lamps = l.lamps;
    v.day = int(a[A::Day]);
    v.cloud = a[A::Cloud]; v.fog = a[A::Fog]; v.wind = a[A::Wind];
    const float from = a[A::From] * .01745329f;
    v.from[0] = std::sin(from); v.from[1] = std::cos(from);
    v.rain = a[A::Rain]; v.wet = a[A::Rain] > 0 ? 1.f : 0.f; v.snow = a[A::Snow];
    auto sun = sky::sun_dir(a[A::Hour]);
    if (s.air.own_sun) sun = sky::from(s.air.sun[0] * .01745329f, s.air.sun[1] * .01745329f);
    v.blaze = s.air.bright; v.skylight = s.air.skylight;
    // Where the sun is under the world's edge its light comes from just over it: the shadow maps need a direction.
    v.sun[0] = sun.x; v.sun[1] = (std::min)(sun.y, -.035f); v.sun[2] = sun.z;
    if (g_slot == 0 && !s.air.own_sun) v.sun[1] = 0;                     // the live town: as it has it by its date
    v.reach = city::kFar;
    v.clear = a[A::Sees] > 0 ? a[A::Sees] * kMetre / 3.f : 4000.f * kMetre;
    const float day[3] = {.50f, .62f, .76f}, dark[3] = {.018f, .025f, .05f}, dusk[3] = {.62f, .34f, .20f};
    for (int k = 0; k < 3; ++k) v.mist[k] = films::mix(films::mix(day[k], dark[k], v.night), dusk[k] * (1 - v.night * .7f), .55f * v.amber);
    if (now) memcpy(v.mist, now->mist, sizeof now->mist);
    if (s.air.hazy) memcpy(v.mist, s.air.haze, sizeof s.air.haze);
    v.mist[3] = 1;
}

void look_from(const films::View& c, int width, int height, city::View& v, float fov) {
    float at[3], eye[3];
    to_level(c.at, at); to_level(c.eye, eye);
    float f[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]};
    const float l = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (l < 1e-3f) f[2] = 1; else for (float& k : f) k /= l;
    float r[3] = {f[2], 0, -f[0]};                                     // level: x east, y down, z north
    const float m = std::sqrt(r[0] * r[0] + r[2] * r[2]);
    if (m < 1e-4f) { r[0] = 1; r[2] = 0; } else { r[0] /= m; r[2] /= m; }
    float up[3] = {f[1] * r[2], f[2] * r[0] - f[0] * r[2], -f[1] * r[0]};      // f x r, upwards (y below nought)
    if (up[1] > 0) for (float& k : up) k = -k;
    const float a = c.roll * .01745329f, cs = std::cos(a), sn = std::sin(a);
    for (int k = 0; k < 3; ++k) { const float x = r[k], y = up[k]; r[k] = x * cs + y * sn; up[k] = y * cs - x * sn; }
    for (int k = 0; k < 3; ++k) { v.rows[k] = r[k]; v.rows[4 + k] = up[k]; v.rows[8 + k] = -f[k]; }
    for (int i = 0; i < 3; ++i) v.rows[4 * i + 3] = eye[i];
    memset(v.proj, 0, sizeof v.proj);
    const float t = c.lens / std::tan(fov * .5f * .01745329f), zn = 24.f, zf = 1.2e6f;
    v.proj[0] = t * height / width; v.proj[5] = t; v.proj[10] = -(zf + zn) / (zf - zn); v.proj[11] = -1; v.proj[14] = -2 * zf * zn / (zf - zn);
    v.width = width; v.height = height;
}

namespace {
// All that burns in this moment: the set's own lamps, those a line of the shot has turned up or down, and the shot's own.
bool lamps(const Scene& s) {
    if (g_slot == 0 && s.shot->lights.empty()) { city::lamps(nullptr, 0); return false; }          // the town's own, as they are
    static std::vector<city::Lamp> list;
    list.clear();
    size_t n = 0;
    const auto* own = city::file() ? city::file()->get<city::Lamp>("LAMP", n) : nullptr;
    const auto p = info(s.shot->set);
    std::vector<bool> used(s.shot->lights.size(), false);
    // The squares in which a lamp is looked up lie over the town. At home, far south of it, a film's lamps have therefore never reached what the
    // film brings with it, only the level and her; the films were lit with that in mind. `light ... things` is the word for one that shall.
    bool beyond = false;
    if (at_home(*s.shot)) for (const auto& q : s.shot->lights) beyond = beyond || q.things;      // (at home the empty set lies where the town lies, with squares of its own)
    const auto outside = [](const city::Lamp& l) { constexpr float kEnd = city::kSide * 1024.f; return l.x + l.reach < 0 || l.z + l.reach < 0 || l.x - l.reach > kEnd || l.z - l.reach > kEnd; };
    const auto power = [&](const films::Light& l, float whole) {
        const float t = films::clamp01((s.ms - float(l.at)) / float((std::max)(1, (std::min)(l.length, s.shot->total - l.at))));
        const float sec = s.ms * .001f, q = l.last >= 0 ? films::mix(l.power, l.last, t) : l.power;
        return whole * q * (1 - l.flicker * (.5f + .5f * films::wander(sec * 6.3f, float(l.name.size()) + l.p.p[0])));
    };
    for (size_t i = 0; own && i < n; ++i) {
        city::Lamp l = own[i];
        if (i < p->lamps.size() && !p->lamps[i].empty()) for (size_t k = 0; k < s.shot->lights.size(); ++k) {
            const auto& q = s.shot->lights[k];
            if (q.name != p->lamps[i] || q.p.set) continue;
            used[k] = true;
            if (s.ms >= float(q.at) && s.ms < float(q.at) + float(q.length)) l.power = power(q, own[i].power);
        }
        list.push_back(l);
    }
    for (size_t k = 0; k < s.shot->lights.size(); ++k) {
        const auto& q = s.shot->lights[k];
        float a[3], b[3];
        if (used[k] || s.ms < float(q.at) || s.ms >= float(q.at) + float(q.length) || !filmgl::where(s, q.p, a)) continue;
        bool off = false;                                          // `light off NAME at MS` further down
        for (const auto& o : s.shot->lights) off = off || (o.name == q.name && !o.p.set && o.power <= 0 && s.ms >= float(o.at));
        if (off) continue;
        if (q.to.set && filmgl::where(s, q.to, b)) { const float t = films::clamp01((s.ms - float(q.at)) / float((std::max)(1, (std::min)(q.length, s.shot->total - q.at)))); for (int i = 0; i < 3; ++i) a[i] = films::mix(a[i], b[i], t); }
        list.push_back({a[0] * kMetre + g_base_at[0], a[1] * kMetre + g_base_at[1], a[2] * kMetre + g_base_at[2], q.reach * kMetre, q.rgb[0], q.rgb[1], q.rgb[2], -power(q, 1)});       // below nought: it shines all round
        if (beyond && !q.things && outside(list.back())) list.pop_back();
    }
    for (const films::Fx& f : s.shot->fx) {                            // a shot lights what is round it
        const float since = (s.ms - float(f.at)) * .001f;
        float tip[3], way[3];
        if (f.name != "muzzle" || since < 0 || since >= films::kFlash || !filmgl::muzzle(s, f, tip, way)) continue;
        for (int i = 0; i < 3; ++i) tip[i] += way[i] * .2f * f.size;
        list.push_back({tip[0] * kMetre + g_base_at[0], tip[1] * kMetre + g_base_at[1], tip[2] * kMetre + g_base_at[2], 7 * kMetre, 1, .70f, .36f, -.75f * std::sqrt(f.size) * f.strength});
    }
    city::lamps(list.data(), list.size(), beyond);
    return !list.empty();
}
}

namespace { void whole_picture(const Scene& s, const city::View& v_); }
void draw(const Scene& s, const city::View& v) {
    if (g_open.empty() || !s.shot) return;
    const city::Backlot here(g_slot);
    memcpy(g_base_at, kInSet, sizeof g_base_at);
    whole_picture(s, v);
}
void draw_live(const Scene& s, const city::View& v, city::Loader gl) {
    std::string why;
    if (!s.shot || !open("nothing", gl, why)) { static bool told = false; if (!told) log("film: nothing can be put into the live level: %s", why.c_str()); told = true; return; }
    const city::Backlot here(g_slot);
    // The empty set lies where the town lies: both count from the same corner.
    city::place(city::kX * 1024.f, 2560.f, city::kZ * 1024.f);
    const double step[3] = {58368., 2560., 40960.};                       // her front doorstep, film_home.h
    g_base_at[0] = float(step[0] - city::kX * 1024.); g_base_at[1] = float(2560. - step[1]); g_base_at[2] = float(step[2] - city::kZ * 1024.);
    // `air game` and behind it `fog .1`, `sees 4000`, `haze rrggbb`: so far, and in this colour, one sees what the film itself puts there.
    city::View w = v;
    const films::Air& a = s.shot->air;
    const auto given = [&](int i) { return (a.given >> i & 1u) != 0; };
    if (given(films::Air::Fog)) { w.fog = a.v[films::Air::Fog]; w.clear = (w.fog < .004f ? 1e6f : 80.f * std::pow(w.fog, -1.6f)) * kMetre / 3.f; /* (as the films were made with) */ }
    if (given(films::Air::Sees)) w.clear = a.v[films::Air::Sees] * kMetre / 3.f;
    if (a.hazy) memcpy(w.mist, a.haze, sizeof a.haze);
    whole_picture(s, w);
    filmgl::soft(s, w);
}
namespace {
void whole_picture(const Scene& s, const city::View& v_) {
    city::View v = v_;
    if (!at_home(*s.shot)) v.quality = g_quality;                          // (the live picture comes with its own)
    for (const films::Flat& f : s.shot->flats) if (f.who == "all" || f.who == "people") {
        v.flat[0] = f.much;
        unsigned c = 0;
        for (float x : f.rgb) c = c << 8 | unsigned(std::pow(films::clamp01(x), 1 / 2.2f) * 255 + .5f);
        v.flat[1] = float(c);
    }
    things(s);
    people(s);
    // The shadow maps look at the ground a little way before the lens.
    if (at_home(*s.shot)) city::look_at(2560.f - v.rows[7] - 700.f + v.rows[9] * 1800.f);        // y goes down in the level
    else {
        const float x = float(v.rows[3] - g_at[0]) / kMetre - v.rows[8] * 4, z = float(v.rows[11] - g_at[2]) / kMetre - v.rows[10] * 4;
        // On a roof or a cliff the shadow maps lie where the lens looks, not on the ground far below.
        const films::View c = camera(s);
        float high = ground(s.shot->set, x, z);
        if (std::hypot(c.at[0] - c.eye[0], c.at[2] - c.eye[2]) < 25 && c.at[1] - 1.8f > high + 4) high = c.at[1] - 1.5f;
        const float far_ = c.focus > 0 ? c.focus : std::sqrt((c.at[0] - c.eye[0]) * (c.at[0] - c.eye[0]) + (c.at[1] - c.eye[1]) * (c.at[1] - c.eye[1]) + (c.at[2] - c.eye[2]) * (c.at[2] - c.eye[2]));
        city::look_at(high * kMetre, far_ * kMetre);
    }
    filmgl::pose_all(s);
    if (lamps(s)) v.lamps = 1;
    // What the town would draw among its own things and into its shadows stays away meanwhile.
    struct Aside {                                                 // (given back whatever is thrown)
        decltype(city::also_cast(nullptr)) others = city::also_cast(&filmgl::cast);
        decltype(city::among) among = city::among;
        Aside() { city::among = nullptr; }
        ~Aside() { city::also_cast(others); city::among = among; }
    };
    { const Aside aside; city::draw(v); }
    filmgl::solid(s, v);
}
}   // namespace
std::wstring g_game; std::string g_wears;
void game(const wchar_t* f) { const std::lock_guard<std::mutex> hold(g_gate); g_game = f; }
std::wstring game() { const std::lock_guard<std::mutex> hold(g_gate); return g_game; }
void lara_wears(const std::string& o) { const std::lock_guard<std::mutex> hold(g_gate); g_wears = o; }
std::string lara_wears() { const std::lock_guard<std::mutex> hold(g_gate); return g_wears; }
std::string g_expedition = "OUTFIT_TR1_CLASSIC";
void lara_expedition(const std::string& o) { const std::lock_guard<std::mutex> hold(g_gate); if (!o.empty()) g_expedition = o; }
std::string lara_expedition() { const std::lock_guard<std::mutex> hold(g_gate); return g_expedition; }
std::wstring folder() { const std::lock_guard<std::mutex> hold(g_gate); return g_root; }
double milliseconds() { const city::Backlot here(g_slot); return city::stats().gpu_ms; }
} }
