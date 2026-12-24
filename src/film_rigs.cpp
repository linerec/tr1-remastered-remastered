#include "film_rigs.h"

#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <set>

#include "common.h"
#include "film_model.h"
#include "film_play.h"
#include "film_stage.h"

namespace trmod { namespace film_rigs {
namespace {
std::map<std::string, std::shared_ptr<filmmodel::Model>> g_models;        // by the file's name; empty: not there

const filmmodel::Model* model(const std::string& name) {
    const auto i = g_models.find(name);
    if (i != g_models.end()) return i->second.get();
    std::string why;
    auto m = filmmodel::read((filmstage::folder() + L"\\models\\" + std::wstring(name.begin(), name.end()) + L".fmd").c_str(), why);
    if (!m) log("film: %s has no bones here: %s", name.c_str(), why.c_str());
    else {                                                                 // only the bones: its skin and pictures are the renderer's
        std::vector<uint8_t>().swap(m->pics); std::vector<filmmodel::Vertex>().swap(m->v);
        std::vector<uint32_t>().swap(m->i); std::vector<int16_t>().swap(m->shapes);
    }
    return (g_models[name] = m).get();
}
filmmodel::M34 upright(const films::Pose& at, float scale) {              // as film_gl.cpp has it, stands()
    filmmodel::M34 o;
    if (at.turned) { for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) o.m[i][k] = at.m[i][k] * scale; }
    else {
        const float a = at.yaw * .01745329f, s = std::sin(a) * scale, c = std::cos(a) * scale;
        o.m[0][0] = c; o.m[0][2] = s; o.m[2][0] = -s; o.m[2][2] = c; o.m[1][1] = scale;
    }
    for (int k = 0; k < 3; ++k) o.m[k][3] = at.p[k];
    return o;
}
}   // namespace

void carried(const films::Pose& q, films::Pose& o) {
    const float a = o.yaw * .01745329f, sn = std::sin(a), cs = std::cos(a), turn[3][3] = {{cs, 0, sn}, {0, 1, 0}, {-sn, 0, cs}};
    float base[3][3];
    const float b = q.yaw * .01745329f, bs = std::sin(b), bc = std::cos(b), level[3][3] = {{bc, 0, bs}, {0, 1, 0}, {-bs, 0, bc}};
    memcpy(base, q.turned ? q.m : level, sizeof base);
    float p[3];
    for (int k = 0; k < 3; ++k) p[k] = q.p[k] + base[k][0] * o.p[0] + base[k][1] * o.p[1] + base[k][2] * o.p[2];
    memcpy(o.p, p, sizeof p);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { o.m[i][j] = 0; for (int k = 0; k < 3; ++k) o.m[i][j] += base[i][k] * turn[k][j]; }
    o.turned = true;
    o.yaw = std::atan2(o.m[0][2], o.m[2][2]) * 57.29578f;
    o.in.clear();
}
bool ride(films::Pose& p) {
    if (p.in.empty()) return true;
    const films::Pose q = filmplay::where(films::Shot(), p.in, 0);
    if (!q.there) { static std::set<std::string> told; if (told.insert(p.in).second) log("film: nobody knows where %s is", p.in.c_str()); return false; }
    carried(q, p);
    return true;
}
void tick(const films::Shot& s, const std::vector<films::Cast>& cast, float ms) {
    static std::vector<filmmodel::Row> now, was;
    static std::vector<filmmodel::M34> world;
    for (int riders = 0; riders < 2; ++riders) for (const films::Cast& c : cast) {        // who goes with another comes after him
        if (c.kind != "own" || !films::shown(s, c.id, ms)) continue;
        const films::Playing play = films::playing(s, c.id, ms);
        films::Pose at = films::place(s, c.id, ms);
        if (!at.there || at.in.empty() != (riders == 0) || (play.now && !play.now->with.empty())) continue;
        const auto* const m = model(c.model);
        if (!m) continue;
        if (riders && !ride(at)) continue;
        if (!riders) {                                                     // on the level's floor: as high as it was put there (film_live.inl)
            bool floor = false;
            for (const films::Path& q : s.paths) if (q.who == c.id) for (const films::Mark& k : q.at) floor = floor || !k.exact;
            const films::Pose before = floor ? filmplay::where(s, c.id, ms) : at;
            if (before.there) at.p[1] = before.p[1];
        }
        const int k = play.now ? m->find(play.now->clip) : -1, w = play.was ? m->find(play.was->clip) : -1;
        const auto bones = [&](int i) { return i >= 0 && m->clip[size_t(i)].kind == 0; };
        m->pose(bones(k) ? k : -1, play.at, at.walked, now);
        if (bones(k) && bones(w) && play.much < 1) { m->pose(w, play.before, at.walked, was); for (size_t i = 0; i < now.size(); ++i) now[i] = filmmodel::between(was[i], now[i], play.much); }
        m->stand(now, world);
        const filmmodel::M34 place = upright(at, c.scale);
        const auto tell = [&](const char* part, int bone, const float* p) {
            const filmmodel::M34 all = place * world[size_t(bone)];
            films::Pose o;
            all.apply(p, o.p);
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) o.m[i][j] = all.m[i][j] / c.scale;
            o.there = o.turned = true;
            o.speed = -1;
            o.yaw = std::atan2(o.m[0][2], o.m[2][2]) * 57.29578f;
            filmplay::stands(c.id + "." + part, o);
        };
        const float none[3] = {};
        for (size_t i = 0; i < m->bone.size(); ++i) tell(m->bone[i].name, int(i), none);
        for (const filmmodel::Spot& q : m->spot) if (q.bone >= 0 && size_t(q.bone) < world.size()) tell(q.name, q.bone, q.p);
    }
}
void forget() { g_models.clear(); }
} }
