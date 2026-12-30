// Models of the player's own game as models of a film: ITEM\NAME.TRM with the pieces' places and the moves of a level's .PDP, read from his
// installation at run time and never copied anywhere. Lara is several files: her outfit, head, hands, braid. No card, no game's memory here.
#pragma once
#include <set>

#include "film_model.h"

namespace trmod { namespace filmgame {
using filmmodel::Model;
inline bool whole(const std::wstring& path, std::vector<uint8_t>& out) {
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
template<class T> T at(const std::vector<uint8_t>& b, size_t o) { T v{}; if (o + sizeof v <= b.size()) memcpy(&v, b.data() + o, sizeof v); return v; }

// The seven arrays of a .PDP (laras_home/objimport.py), the same in all three games.
struct Moves {
    std::vector<uint8_t> raw;
    size_t from[7] = {}, count[7] = {};                              // anims 32, changes 6, dispatches 8, commands 2, trees 4, frames 2, objects 18 bytes each
    bool load(const std::wstring& path) {
        static constexpr size_t size[7] = {32, 6, 8, 2, 4, 2, 18};
        if (!whole(path, raw)) return false;
        size_t o = 0;
        for (int k = 0; k < 7; ++k) { count[k] = at<uint32_t>(raw, o); from[k] = o + 4; o += 4 + count[k] * size[k]; if (o > raw.size()) return false; }
        return true;
    }
};
struct Named { int game; const char* model; const char* level; int object; };
// Which of her outfits go without the fingerless gloves: the game's own list (tomb1.dll 0x6EEAB, a bit for each number), by name.
inline bool gloveless(const std::string& outfit) {
    for (const char* n : {"TR1_GYM", "TR2_HOME", "TR2_VEGAS", "TRX_GREEK", "TRX_EXPLORER", "TRX_ATLANTEAN", "TRX_WETSUIT", "TRX_DRAGON"}) if (outfit.find(n) != std::string::npos) return true;
    return false;
}
// Where the moves of a model are found if the script does not say (`cast wolf game 1 WOLF`; `... from LEVEL1 7`).
constexpr Named kNamed[] = {
    {1, "WOLF", "LEVEL1", 7}, {1, "BEAR", "LEVEL1", 8}, {1, "BAT", "LEVEL1", 9}, {1, "CROCODILE", "LEVEL5", 10}, {1, "LION", "LEVEL4", 12}, {1, "LIONESS", "LEVEL4", 13}, {1, "APE", "LEVEL4", 15},
    {1, "DINOSAUR", "LEVEL3A", 18}, {1, "RAPTOR", "LEVEL3A", 19}, {1, "WARRIOR1", "LEVEL10B", 20}, {1, "CENTAUR", "LEVEL10C", 23}, {1, "LARSON", "GYM", 27}, {1, "PIERRE", "GYM", 28}, {1, "MERCENARY1", "LEVEL10A", 30},
    {1, "MERCENARY2", "LEVEL10A", 31}, {1, "MERCENARY3", "GYM", 32}, {1, "KOLD", "GYM", 32}, {1, "NATLA", "LEVEL10C", 33}, {1, "EVIL_NATLA", "LEVEL10C", 34}, {1, "PLAYER_2_CUT1", "CUT1", 78}, {1, "PLAYER_2_CUT3", "CUT3", 78}, {3, "PUNK1", "GYM", 9}, {2, "WINSTON", "GYM", 184}, {1, "LARA", "GYM", 0}};

struct Matrix3 { float m[3][3]; };
inline Matrix3 decode(uint32_t w) {                                   // y x z, ten bits each, the game's axes
    const float k = 6.28318531f / 1024.f, x = float(w >> 20 & 1023) * k, y = float(w >> 10 & 1023) * k, z = float(w & 1023) * k;
    const float cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z), sz = std::sin(z);
    return {{{cy * cz + sy * sx * sz, -cy * sz + sy * sx * cz, sy * cx}, {cx * sz, cx * cz, -sx}, {-sy * cz + cy * sx * sz, sy * sz + cy * sx * cz, cy * cx}}};
}
inline void quaternion(const Matrix3& a, float* q) {
    const auto& m = a.m;
    const float t = m[0][0] + m[1][1] + m[2][2];
    if (t > 0) { const float s = std::sqrt(t + 1) * 2; q[3] = s / 4; q[0] = (m[2][1] - m[1][2]) / s; q[1] = (m[0][2] - m[2][0]) / s; q[2] = (m[1][0] - m[0][1]) / s; }
    else {
        const int i = m[0][0] > m[1][1] ? (m[0][0] > m[2][2] ? 0 : 2) : (m[1][1] > m[2][2] ? 1 : 2), j = (i + 1) % 3, k = (i + 2) % 3;
        const float s = std::sqrt((std::max)(1e-9f, 1 + m[i][i] - m[j][j] - m[k][k])) * 2;
        q[i] = s / 4; q[3] = (m[k][j] - m[j][k]) / s; q[j] = (m[j][i] + m[i][j]) / s; q[k] = (m[k][i] + m[i][k]) / s;
    }
}
constexpr float kUnit = 1.f / 434.f;
// Bones: 0 the root, 1.. the pieces, named j0 j1 ...
inline bool skeleton(const Moves& p, int object, Model& m, size_t& row) {
    for (size_t k = 0; k < p.count[6]; ++k) {
        const size_t o = p.from[6] + 18 * k;
        if (at<uint32_t>(p.raw, o) != uint32_t(object)) continue;
        row = k;
        const int n = at<uint16_t>(p.raw, o + 4);
        const uint32_t tree = at<uint32_t>(p.raw, o + 8);
        if (n < 1 || n > 60) return false;
        filmmodel::Bone root = {-1, {0, 0, 0, 0, 0, 0, 1}, "root"};
        m.bone.assign(1, root);
        std::vector<int> stack;
        int last = 0;
        for (int j = 0; j < n; ++j) {
            filmmodel::Bone b = {0, {0, 0, 0, 0, 0, 0, 1}, {}};
            sprintf_s(b.name, "j%d", j);
            if (j) {
                const size_t t = p.from[4] + 4 * (size_t(tree) + size_t(j - 1) * 4);
                const int flags = at<int32_t>(p.raw, t);
                if (flags & 1) { if (stack.empty()) return false; last = stack.back(); stack.pop_back(); }
                if (flags & 2) stack.push_back(last);
                b.parent = last + 1;
                b.rest[0] = at<int32_t>(p.raw, t + 4) * kUnit; b.rest[1] = -at<int32_t>(p.raw, t + 8) * kUnit; b.rest[2] = at<int32_t>(p.raw, t + 12) * kUnit;
                last = j;
            }
            m.bone.push_back(b);
        }
        return true;
    }
    return false;
}
// The move a<n> of an object, n counted from its first.
inline bool move(const Moves& p, size_t row, int n, Model& m) {
    const size_t o = p.from[6] + 18 * row;
    const int first = at<uint16_t>(p.raw, o + 16), pieces = int(m.bone.size()) - 1;
    const size_t a = size_t(first + n);
    if (n < 0 || a >= p.count[0]) return false;
    const size_t q = p.from[0] + 32 * a;
    const int rate = (std::max)(1, int(p.raw[q + 4])), from = at<uint16_t>(p.raw, q + 16), to = at<uint16_t>(p.raw, q + 18), next = at<uint16_t>(p.raw, q + 20);
    const uint32_t frames = uint32_t((to - from) / rate + 1);
    const size_t data = p.from[5] + at<uint32_t>(p.raw, q), size = 20 + 4 * size_t(pieces);
    if (to < from || frames > 4000 || data + frames * size > p.from[5] + 2 * p.count[5]) return false;
    filmmodel::Clip c = {};
    sprintf_s(c.name, "a%d", n);
    c.fps = 30.f / rate; c.frames = frames; c.loop = next == a; c.at = m.rows.size();
    for (uint32_t f = 0; f < frames; ++f) {
        const size_t d = data + f * size;
        if (at<int16_t>(p.raw, d + 18) != pieces) { m.rows.resize(size_t(c.at)); return false; }
        m.rows.push_back({{0, 0, 0}, {0, 0, 0, 1}});
        for (int j = 0; j < pieces; ++j) {
            filmmodel::Row r;
            memcpy(&r, m.bone[size_t(j) + 1].rest, sizeof r);
            if (!j) { r.p[0] = at<int16_t>(p.raw, d + 12) * kUnit; r.p[1] = -at<int16_t>(p.raw, d + 14) * kUnit; r.p[2] = at<int16_t>(p.raw, d + 16) * kUnit; }
            quaternion(decode(at<uint32_t>(p.raw, d + 20 + 4 * size_t(j))), r.q);
            r.q[0] = -r.q[0]; r.q[2] = -r.q[2];                          // the game's y goes down
            m.rows.push_back(r);
        }
    }
    m.clip.push_back(c);
    return true;
}
// Moves of ours for this rig: models\clips_NAME.fmd, bones with the same names in whatever order they hang.
inline int borrow(const std::wstring& path, Model& m) {
    std::string why;
    const auto from = filmmodel::read(path.c_str(), why, true);
    if (!from) return 0;
    std::vector<int> of(m.bone.size(), -1);
    for (size_t k = 0; k < m.bone.size(); ++k) of[k] = from->bone_of(m.bone[k].name);
    std::vector<filmmodel::Row> pose;
    std::vector<filmmodel::M34> world, own(m.bone.size());
    int n = 0;
    for (size_t c = 0; c < from->clip.size(); ++c) {
        filmmodel::Clip q = from->clip[c];
        if (q.kind != 0) continue;
        const auto* rows = from->rows.data() + q.at;
        q.at = m.rows.size();
        for (uint32_t f = 0; f < q.frames; ++f) {
            pose.assign(rows + f * from->bone.size(), rows + (f + 1) * from->bone.size());
            from->stand(pose, world);
            for (size_t k = 0; k < m.bone.size(); ++k) {
                filmmodel::Row r;
                memcpy(&r, m.bone[k].rest, sizeof r);
                const int up = m.bone[k].parent;
                if (of[k] < 0) { own[k] = up >= 0 ? own[size_t(up)] * matrix(r) : matrix(r); m.rows.push_back(r); continue; }
                own[k] = world[size_t(of[k])];
                const filmmodel::M34 rel = up >= 0 ? inverse(own[size_t(up)]) * own[k] : own[k];
                Matrix3 t;
                for (int i = 0; i < 3; ++i) { for (int j = 0; j < 3; ++j) t.m[i][j] = rel.m[i][j]; r.p[i] = rel.m[i][3]; }
                quaternion(t, r.q);
                m.rows.push_back(r);
            }
        }
        m.clip.push_back(q);
        ++n;
    }
    return n;
}
// One .TRM behind what is there. piece: all of it hangs on this one (a head whose own bones move its face), -1: by its own numbers.
// face: the file has joints of its own; they lie behind her bones from there on.
// Which corners are what she has on her back, bag and straps: pieces by themselves that go with the chest alone and wear the bag's picture. The bag is
// the one that stands far out behind her (posture_skin.h, strap_on(), for the live level).
inline std::vector<uint8_t> on_her_back(const Model& m, size_t first, const std::vector<uint32_t>& t) {
    const size_t n = m.v.size() - first;
    std::vector<uint32_t> up(n), order(n);
    for (uint32_t i = 0; i < n; ++i) up[i] = order[i] = i;
    const auto top = [&](uint32_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
    const auto place = [&](uint32_t i) { return m.v[first + i].p; };
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return memcmp(place(a), place(b), 12) < 0; });
    for (size_t i = 1; i < n; ++i) if (!memcmp(place(order[i]), place(order[i - 1]), 12)) up[top(order[i])] = top(order[i - 1]);
    for (size_t k = 0; k + 2 < t.size(); k += 3) { up[top(t[k])] = top(t[k + 1]); up[top(t[k + 1])] = top(t[k + 2]); }
    std::vector<uint8_t> other(n, 0), bag(n, 0), out(n, 0);
    for (uint32_t i = 0; i < n; ++i) { const auto& v = m.v[first + i]; for (int k = 0; k < 3; ++k) if (v.w[k] && v.b[k] != 8) other[top(i)] = 1; }
    int picture = -1;
    for (uint32_t i = 0; i < n; ++i) if (!other[top(i)] && place(i)[2] < -70 * kUnit) { bag[top(i)] = 1; picture = m.v[first + i].pad[0]; }
    for (uint32_t i = 0; i < n; ++i) out[i] = uint8_t(!other[top(i)] && picture >= 0 && m.v[first + i].pad[0] == picture);
    return out;
}
inline bool body(const std::wstring& path, Model& m, std::vector<uint16_t>& pictures, int piece, const float* add = nullptr, int face = 0, bool dressed = false) {
    std::vector<uint8_t> b;
    if (!whole(path, b) || b.size() < 40 || memcmp(b.data(), "TRM\x02", 4)) return false;
    const uint32_t shaders = at<uint32_t>(b, 4);
    if (shaders > 64) return false;
    size_t o = 8 + 44 * size_t(shaders);
    const uint32_t n = at<uint32_t>(b, o);
    if (n > 64) return false;
    const size_t base = pictures.size();
    for (uint32_t k = 0; k < n; ++k) pictures.push_back(at<uint16_t>(b, o + 4 + 2 * k));
    o = (o + 4 + 2 * n + 3) & ~size_t(3);
    // What comes last is always the triangles and the corners; what may stand between them moves a face.
    uint32_t ni = 0, nv = 0;
    size_t q = o;
    for (; q + 8 < b.size(); q += 4) {
        ni = at<uint32_t>(b, q); nv = at<uint32_t>(b, q + 4);
        if (ni && ni % 3 == 0 && nv && nv < 65536 && q + 8 + ((size_t(ni) * 2 + 3) & ~size_t(3)) + size_t(nv) * 24 == b.size()) break;
    }
    if (q + 8 >= b.size()) return false;
    const size_t tri = q + 8, first = m.v.size(), corner = b.size() - size_t(nv) * 24;
    float at_[3] = {};
    if (piece >= 0 && size_t(piece) + 1 >= m.bone.size()) return false;
    if (piece >= 0) {                                                 // that piece's own place at rest
        filmmodel::M34 w;
        std::vector<int> chain;
        for (int k = piece + 1; k >= 0; k = m.bone[size_t(k)].parent) chain.push_back(k);
        for (int k : chain) for (int i = 0; i < 3; ++i) at_[i] += m.bone[size_t(k)].rest[i];
    }
    for (uint32_t k = 0; k < nv; ++k) {
        const uint8_t* r = b.data() + corner + 24 * size_t(k);
        filmmodel::Vertex v = {};
        memcpy(v.p, r, 12);
        v.p[0] *= kUnit; v.p[1] *= -kUnit; v.p[2] *= kUnit;
        if (add) for (int i = 0; i < 3; ++i) v.p[i] += add[i];
        const float nx = (r[12] - 127.f) / 127.f, ny = -(r[13] - 127.f) / 127.f, nz = (r[14] - 127.f) / 127.f, l = (std::max)(.01f, std::sqrt(nx * nx + ny * ny + nz * nz));
        v.n[0] = int8_t(nx / l * 127); v.n[1] = int8_t(ny / l * 127); v.n[2] = int8_t(nz / l * 127);
        const float tx = std::fabs(ny) < .9f ? nz : 0, tz = std::fabs(ny) < .9f ? -nx : 1;
        v.t[0] = int8_t(tx * 127); v.t[2] = int8_t(tz * 127); v.t[3] = 127;
        v.uv[0] = r[19] / 255.f; v.uv[1] = r[23] / 255.f;
        if (face) for (int i = 0; i < 3; ++i) { if (r[16 + i] >= 30) return false; v.b[i] = uint8_t(face + r[16 + i]); v.w[i] = r[20 + i]; }
        else if (piece >= 0) { v.b[0] = uint8_t(piece + 1); v.w[0] = 255; }
        else {
            int sum = (std::max)(1, r[20] + r[21] + r[22]), left = 255;
            for (int i = 0; i < 3; ++i) { v.b[i] = uint8_t((std::min)(int(r[16 + i]) + 1, int(m.bone.size()) - 1)); v.w[i] = uint8_t(r[20 + i] * 255 / sum); left -= v.w[i]; }
            v.w[0] = uint8_t(v.w[0] + left);
        }
        v.ao = 255;
        v.pad[0] = r[15];
        m.v.push_back(v);
    }
    // One part for every picture; a triangle's picture is its first corner's.
    std::vector<uint32_t> t(ni);
    for (uint32_t k = 0; k < ni; ++k) t[k] = at<uint16_t>(b, tri + 2 * size_t(k));
    float turned = 0;
    for (uint32_t k = 0; k + 2 < ni; k += 3) {
        if (t[k] >= nv || t[k + 1] >= nv || t[k + 2] >= nv) return false;
        const auto &x = m.v[first + t[k]], &y = m.v[first + t[k + 1]], &z = m.v[first + t[k + 2]];
        const float e[3] = {y.p[0] - x.p[0], y.p[1] - x.p[1], y.p[2] - x.p[2]}, f[3] = {z.p[0] - x.p[0], z.p[1] - x.p[1], z.p[2] - x.p[2]};
        turned += -((e[1] * f[2] - e[2] * f[1]) * x.n[0] + (e[2] * f[0] - e[0] * f[2]) * x.n[1] + (e[0] * f[1] - e[1] * f[0]) * x.n[2]);
    }
    std::vector<uint8_t> cut(ni / 3, 0);                              // the second span of a shader is cut out by its picture, the third seen through
    for (uint32_t s = 0; s < shaders; ++s) for (int k = 1; k < 3; ++k) {
        const uint32_t a = at<uint32_t>(b, 8 + 44 * size_t(s) + 20 + 8 * size_t(k)), c = at<uint32_t>(b, 8 + 44 * size_t(s) + 24 + 8 * size_t(k));
        for (uint32_t i = a / 3; i < (a + c) / 3 && i < cut.size(); ++i) cut[i] = uint8_t(k);
    }
    const std::vector<uint8_t> back = dressed ? on_her_back(m, first, t) : std::vector<uint8_t>();
    for (size_t p = 0; p <= n; ++p) for (int kind = 0; kind < 3; ++kind) for (uint32_t pack = 0; pack < (dressed ? 2u : 1u); ++pack) {
        filmmodel::Part part = {uint32_t(m.i.size()), 0, int32_t(m.mat.size()), pack ? uint32_t(filmmodel::Pack) : 0u};
        for (uint32_t k = 0; k + 2 < ni; k += 3) {
            if (m.v[first + t[k]].pad[0] != p || cut[k / 3] != kind || (dressed && back[t[k]] != pack)) continue;
            m.i.push_back(uint32_t(first + t[k])); m.i.push_back(uint32_t(first + t[k + (turned < 0 ? 2 : 1)])); m.i.push_back(uint32_t(first + t[k + (turned < 0 ? 1 : 2)]));
        }
        part.count = uint32_t(m.i.size()) - part.first;
        if (!part.count) continue;
        filmmodel::Material q_ = {{1, 1, 1, 1}, .82f, 0, 0, 0, p ? int32_t(base + p - 1) : -1, uint32_t(filmmodel::NoSnow) | (kind == 1 ? uint32_t(filmmodel::Cut | filmmodel::BothSides) : kind == 2 ? uint32_t(filmmodel::Soft) : 0u), {}};
        m.mat.push_back(q_);
        m.part.push_back(part);
    }
    return true;
}
// The pictures, TEX\<n>.DDS in BC7, laid side by side as the models of ours have them (colour only).
inline void colours(const std::wstring& folder, const std::vector<uint16_t>& ids, Model& m) {
    uint32_t side = 0, mips = 0;
    std::vector<std::vector<uint8_t>> all(ids.size());
    for (size_t k = 0; k < ids.size(); ++k) {
        whole(folder + L"\\TEX\\" + std::to_wstring(ids[k]) + L".DDS", all[k]);
        const auto& b = all[k];
        if (b.size() < 148 || memcmp(b.data() + 84, "DX10", 4)) { all[k].clear(); continue; }
        const uint32_t w = at<uint32_t>(b, 16);
        if (!side || w > side) { side = w; mips = (std::min)(13u, (std::max)(1u, at<uint32_t>(b, 28))); }
    }
    if (!side || side > 4096) return;
    m.pics.resize(16);
    const uint32_t head[4] = {side, uint32_t(ids.size()), mips, 1};
    memcpy(m.pics.data(), head, 16);
    for (uint32_t l = 0; l < mips; ++l) {
        const uint32_t w = (std::max)(1u, side >> l), n = ((w + 3) / 4) * ((w + 3) / 4) * 16;
        for (const auto& b : all) {
            const size_t to = m.pics.size();
            m.pics.resize(to + n);
            if (b.empty()) continue;
            size_t o = 148;
            uint32_t own = at<uint32_t>(b, 16);
            const uint32_t has = (std::min)(13u, (std::max)(1u, at<uint32_t>(b, 28)));
            for (uint32_t k = 0; k < has; ++k, own = (std::max)(1u, own / 2)) {
                const uint32_t s = ((own + 3) / 4) * ((own + 3) / 4) * 16;
                if (own == w) { if (o + s <= b.size()) memcpy(m.pics.data() + to, b.data() + o, s); break; }
                o += s;
            }
        }
    }
}
// One of its own moves more: a7 is the eighth of its object.
inline bool more(Model& m, const std::string& clip) {
    if (m.moves.empty() || clip.size() < 2 || clip[0] != 'a' || clip[1] < '0' || clip[1] > '9') return false;
    Moves p;
    return p.load(m.moves) && move(p, m.moves_row, atoi(clip.c_str() + 1), m);
}
// root: the folder that holds 1, 2 and 3; ours: that of the films. name: LARA (then outfit is the file of what she wears), WOLF ...
inline std::shared_ptr<Model> load(const std::wstring& root, const std::wstring& ours, int game, const std::string& name, const std::string& outfit, std::string level, int object, std::string& why) {
    std::shared_ptr<Model> none;
    for (char c : name + outfit + level) if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) { why = "a strange name"; return none; }
    std::string file = name == "KOLD" ? "MERCENARY3" : name;
    int where = game;
    if (level.empty()) { for (const Named& k : kNamed) if (name == k.model && (k.game == game || name == "LARA")) { level = k.level; object = k.object; } if (level == "GYM") where = 1; }
    const auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
    const std::wstring dir = root + L"\\" + std::to_wstring(game), one = root + L"\\1";
    Moves p;
    size_t row = 0;
    const std::wstring moves = root + L"\\" + std::to_wstring(where) + L"\\DATA\\" + wide(level) + L".PDP";
    auto m = std::make_shared<Model>();
    m->name = name;
    if (level.empty()) {                                               // a thing that only stands there: one piece
        m->bone.push_back({-1, {0, 0, 0, 0, 0, 0, 1}, "root"});
        m->bone.push_back({0, {0, 0, 0, 0, 0, 0, 1}, "j0"});
    } else {
        if (!p.load(moves)) { why = "no " + level + ".PDP"; return none; }
        m->moves = moves;
        if (!skeleton(p, object, *m, row)) { why = level + " has no object " + std::to_string(object); return none; }
    }
    m->moves_row = row;
    std::vector<uint16_t> pictures;
    if (name == "LARA") {
        // OUTFIT_X__EDGE: the same with another pair of her hands (the game has REST, RUN, EDGE and GRAB).
        const size_t cut = outfit.find("__");
        const std::string dressed = outfit.empty() ? "OUTFIT_TR1_CLASSIC" : outfit.substr(0, cut), hands = cut == std::string::npos ? "REST" : outfit.substr(cut + 2);
        if (!body(one + L"\\ITEM\\" + wide(dressed) + L".TRM", *m, pictures, -1, nullptr, 0, true)) { why = "no outfit " + outfit; return none; }
        if (m->bone.size() == filmmodel::kCollar) m->extra = filmmodel::kBraid - filmmodel::kCollar;
        body(one + L"\\ITEM\\HEAD_IDLE.TRM", *m, pictures, 14, nullptr, m->extra ? int(filmmodel::kFace) : 0);
        // Fingerless gloves with most of what she wears, as 0x6E7C0 has it: a bit for each outfit without them.
        if (!body(one + (gloveless(dressed) ? L"\\ITEM\\HAND_BARE_" : L"\\ITEM\\HAND_GLOVES_") + wide(hands) + L".TRM", *m, pictures, -1)) body(one + L"\\ITEM\\HAND_BARE_REST.TRM", *m, pictures, -1);
        // Her braid: five links of its own behind the rest, z along each (film_braid.h knows where they are).
        const size_t from = m->v.size();
        if (m->extra && body(one + L"\\ITEM\\OUTFIT_HAIR.TRM", *m, pictures, -1)) {
            for (size_t k = from; k < m->v.size(); ++k) for (int i = 0; i < 3; ++i) if (m->v[k].w[i]) m->v[k].b[i] = uint8_t(filmmodel::kBraid + (std::min)(4, m->v[k].b[i] - 1));
            m->extra += 5;
        }
        colours(one, pictures, *m);
    } else {
        std::wstring in = dir;
        if (!body(dir + L"\\ITEM\\" + wide(file) + L".TRM", *m, pictures, -1)) {
            in = one;
            if (!body(one + L"\\ITEM\\" + wide(file) + L".TRM", *m, pictures, -1)) { why = "no " + file + ".TRM"; return none; }
        }
        // The people of the cut scenes keep their heads in a file of their own, as Lara does. Natla in her clothes: her piece 8.
        if (file.rfind("PLAYER_2_CUT", 0) == 0) body(in + L"\\ITEM\\" + wide(file) + L"_HEAD.TRM", *m, pictures, 8);
        colours(in, pictures, *m);
    }
    // How it stands when the script says nothing: the first picture of its first move, Lara's of her resting one.
    if (!m->moves.empty()) move(p, row, name == "LARA" ? 103 : 0, *m);
    std::string low;
    for (char c : name) low += char(c >= 'A' && c <= 'Z' ? c + 32 : c);
    borrow(ours + L"\\models\\clips_" + wide(low) + L".fmd", *m);
    if (name == "LARA" || m->bone.size() == 16) {                      // a person of fifteen pieces: 3 and 6 the feet, 10 and 13 the hands, 14 the head
        const struct { const char* n; int piece; float x, y, z; } spots[] = {{"hips", 0, 0, 0, 0}, {"foot_l", 3, 0, -.05f, .05f}, {"foot_r", 6, 0, -.05f, .05f}, {"chest", 7, 0, .25f, .12f}, {"back", 7, 0, .25f, -.13f},
            {"hand_r", 10, 0, -.08f, .02f}, {"hand_l", 13, 0, -.08f, .02f}, {"muzzle_r", 10, -.026f, -.25f, .075f}, {"muzzle_l", 13, .024f, -.25f, .075f}, {"head", 14, 0, .12f, 0}, {"mouth", 14, 0, .055f, .115f}, {"eyes", 14, 0, .125f, .10f}};
        for (const auto& s : spots) { filmmodel::Spot q = {}; strcpy_s(q.name, s.n); q.bone = s.piece + 1; q.p[0] = s.x; q.p[1] = s.y; q.p[2] = s.z; m->spot.push_back(q); }
    }
    else {                                                              // others have pieces more: which of them are what
        const struct { const char* name; int chest, hand_r, hand_l, head; } parts[] = {{"WINSTON", 12, 15, 21, 25}, {"MERCENARY3", 1, 8, 5, 2}, {"MERCENARY2", 1, 8, 5, 2}, {"PLAYER_2_CUT3", 1, 7, 4, 8}, {"PLAYER_2_CUT1", 7, 14, 11, 8}};
        for (const auto& of : parts) if (file == of.name) {
            const struct { const char* n; int piece; float x, y, z; } spots[] = {{"chest", of.chest, 0, .25f, .12f}, {"back", of.chest, 0, .25f, -.13f}, {"hand_r", of.hand_r, 0, -.08f, .02f}, {"hand_l", of.hand_l, 0, -.08f, .02f},
                {"head", of.head, 0, .12f, 0}, {"mouth", of.head, 0, .055f, .115f}, {"eyes", of.head, 0, .125f, .10f}};
            for (const auto& s : spots) if (size_t(s.piece) + 1 < m->bone.size()) { filmmodel::Spot q = {}; strcpy_s(q.name, s.n); q.bone = s.piece + 1; q.p[0] = s.x; q.p[1] = s.y; q.p[2] = s.z; m->spot.push_back(q); }
        }
    }
    if (!m->ready()) { why = "damaged"; return none; }
    return m;
}
} }
