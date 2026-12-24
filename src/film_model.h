// Models of our own that move (.fmd, laras_home/films/modelkit.py): reading, posing. No card and no game here; film_gl.cpp draws them.
// Metres; the model stands on 0 0 0 and looks along +z, x to the right, y up, as the sets have it. Quaternions x y z w.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace trmod { namespace filmmodel {
struct Vertex { float p[3]; int8_t n[4], t[4]; float uv[2]; uint8_t b[4], w[4], ao, pad[3]; };
struct Part { uint32_t first, count; int32_t mat; uint32_t flags; };
struct Material { float colour[4], rough, metal, emit, relief; int32_t pic; uint32_t flags, pad[2]; };
struct Bone { int32_t parent; float rest[7]; char name[32]; };
struct Spot { char name[24]; int32_t bone; float p[3]; };
#pragma pack(push, 4)
struct Clip { char name[32]; float fps; uint32_t frames, kind, loop; uint64_t at; float lo[3], span; };       // kind 1: shapes. span of bones: metres a round takes one along
#pragma pack(pop)
static_assert(sizeof(Vertex) == 40 && sizeof(Part) == 16 && sizeof(Material) == 48 && sizeof(Bone) == 64 && sizeof(Spot) == 40 && sizeof(Clip) == 72, "modelkit.py");
enum { BothSides = 1, Cut = 2, Veil = 4, Glow = 8, Wet = 16, Soft = 32, NoSnow = 64 };
enum { Pack = 1 };                                      // of a part: her rucksack with its straps (film_game.h), which a film may take off her

struct M34 {                                          // rows; p -> m * p
    float m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    M34 operator*(const M34& b) const {
        M34 o;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) o.m[i][j] = m[i][0] * b.m[0][j] + m[i][1] * b.m[1][j] + m[i][2] * b.m[2][j] + (j == 3 ? m[i][3] : 0);
        return o;
    }
    void apply(const float* p, float* out) const { float q[3]; for (int i = 0; i < 3; ++i) q[i] = m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2] + m[i][3]; memcpy(out, q, sizeof q); }
};
struct Row { float p[3], q[4]; };
inline M34 matrix(const Row& r) {
    const float x = r.q[0], y = r.q[1], z = r.q[2], w = r.q[3];
    M34 o;
    o.m[0][0] = 1 - 2 * (y * y + z * z); o.m[0][1] = 2 * (x * y - z * w); o.m[0][2] = 2 * (x * z + y * w); o.m[0][3] = r.p[0];
    o.m[1][0] = 2 * (x * y + z * w); o.m[1][1] = 1 - 2 * (x * x + z * z); o.m[1][2] = 2 * (y * z - x * w); o.m[1][3] = r.p[1];
    o.m[2][0] = 2 * (x * z - y * w); o.m[2][1] = 2 * (y * z + x * w); o.m[2][2] = 1 - 2 * (x * x + y * y); o.m[2][3] = r.p[2];
    return o;
}
inline M34 inverse(const M34& a) {                      // of a turn and a move
    M34 o;
    for (int i = 0; i < 3; ++i) { for (int j = 0; j < 3; ++j) o.m[i][j] = a.m[j][i]; o.m[i][3] = -(a.m[0][i] * a.m[0][3] + a.m[1][i] * a.m[1][3] + a.m[2][i] * a.m[2][3]); }
    return o;
}
inline Row between(const Row& a, const Row& b, float t) {
    Row o;
    for (int k = 0; k < 3; ++k) o.p[k] = a.p[k] + (b.p[k] - a.p[k]) * t;
    float d = 0, l = 0;
    for (int k = 0; k < 4; ++k) d += a.q[k] * b.q[k];
    for (int k = 0; k < 4; ++k) { o.q[k] = a.q[k] * (1 - t) + b.q[k] * (d < 0 ? -t : t); l += o.q[k] * o.q[k]; }
    l = l > 1e-12f ? 1 / std::sqrt(l) : 1;
    for (float& q : o.q) q *= l;
    return o;
}

enum { kCollar = 16, kFace = 18, kBraid = 48 };         // LARA's bones behind her root and her fifteen pieces: 2, 30 (film_face.h), and as many as the braid has
struct Model {
    std::string name;
    std::vector<Vertex> v; std::vector<uint32_t> i; std::vector<Part> part; std::vector<Material> mat; std::vector<Bone> bone; std::vector<Spot> spot;
    std::vector<Clip> clip; std::vector<Row> rows; std::vector<int16_t> shapes;
    std::vector<uint8_t> pics;                          // side, layers, mips, 0; then BC7 of colour and shape, mip by mip
    std::vector<M34> unrest;                            // of every bone: from the model's place at rest to the bone's own axes
    float reach = 1;                                    // metres from 0 0 0
    int extra = 0;                                      // of LARA: so many bones more than `bone` has, at the places below (film_gl.cpp, skin())
    bool sewn = false;                                  // the skin at her shoulders goes with her collarbones (posture_skin.h)
    std::wstring moves; size_t moves_row = 0;           // of a game's model: the file of its moves and which object it is there (film_game.h)

    int find(const std::string& s) const { for (size_t k = 0; k < clip.size(); ++k) if (s == clip[k].name) return int(k); return -1; }
    int bone_of(const std::string& s) const { for (size_t k = 0; k < bone.size(); ++k) if (s == bone[k].name) return int(k); return -1; }
    float seconds(int c) const { const Clip& k = clip[size_t(c)]; return float((std::max)(1u, k.loop ? k.frames : k.frames - 1)) / k.fps; }
    // Which two frames, and how far between them. walked: for clips that go by the way.
    void frames(int c, float at, float walked, uint32_t& a, uint32_t& b, float& t) const {
        const Clip& k = clip[size_t(c)];
        if (k.kind == 0 && k.span > 0) at = walked / k.span * seconds(c);
        float f = at * k.fps;
        if (k.loop) { f = std::fmod(f, float(k.frames)); if (f < 0) f += float(k.frames); } else f = (std::min)((std::max)(f, 0.f), float(k.frames - 1));
        a = (std::min)(uint32_t(f), k.frames - 1);
        b = k.loop ? (a + 1) % k.frames : (std::min)(a + 1, k.frames - 1);
        t = f - float(a);
    }
    void pose(int c, float at, float walked, std::vector<Row>& out) const {
        out.resize(bone.size());
        for (size_t k = 0; k < bone.size(); ++k) memcpy(&out[k], bone[k].rest, sizeof(Row));
        if (c < 0 || clip[size_t(c)].kind != 0) return;
        uint32_t a, b; float t;
        frames(c, at, walked, a, b, t);
        const Row* r = rows.data() + clip[size_t(c)].at;
        for (size_t k = 0; k < bone.size(); ++k) out[k] = between(r[a * bone.size() + k], r[b * bone.size() + k], t);
    }
    void stand(const std::vector<Row>& pose_, std::vector<M34>& world) const {        // of every bone, in the model's axes
        world.resize(bone.size());
        for (size_t k = 0; k < bone.size(); ++k) { const M34 m = matrix(pose_[k]); world[k] = bone[k].parent >= 0 ? world[size_t(bone[k].parent)] * m : m; }
    }
    bool ready(bool clips_only = false) {
        for (size_t k = 0; k < bone.size(); ++k) if (bone[k].parent >= int(k) || bone[k].parent < -1) return false;
        std::vector<Row> r; std::vector<M34> w;
        pose(-1, 0, 0, r); stand(r, w);
        unrest.resize(bone.size());
        for (size_t k = 0; k < bone.size(); ++k) unrest[k] = inverse(w[k]);
        reach = .1f;
        for (const Vertex& q : v) reach = (std::max)(reach, std::sqrt(q.p[0] * q.p[0] + q.p[1] * q.p[1] + q.p[2] * q.p[2]));
        for (uint32_t k : i) if (k >= v.size()) return false;
        for (const Vertex& q : v) for (uint8_t b : q.b) if (b >= bone.size() + size_t(extra)) return false;
        for (const Part& p : part) if (size_t(p.first) + p.count > i.size() || p.mat < 0 || size_t(p.mat) >= mat.size()) return false;
        for (const Clip& c : clip) {
            if (!c.frames || c.fps <= 0) return false;
            if (c.kind == 0 ? (c.at + uint64_t(c.frames) * bone.size() > rows.size()) : ((c.at + uint64_t(c.frames) * v.size()) * 4 > shapes.size())) return false;
        }
        return !bone.empty() && (clips_only || (!v.empty() && !part.empty()));
    }
};
inline std::shared_ptr<Model> read(const wchar_t* path, std::string& why, bool clips_only = false) {
    std::shared_ptr<Model> none;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) { why = "no file"; return none; }
    _fseeki64(f, 0, SEEK_END);
    const long long n = _ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    std::vector<uint8_t> raw(n > 16 && n < 1ll << 29 ? size_t(n) : 0);
    const bool ok = !raw.empty() && fread(raw.data(), 1, raw.size(), f) == raw.size();
    fclose(f);
    if (!ok || memcmp(raw.data(), "TRFILM01", 8)) { why = "no model"; return none; }
    uint32_t count;
    memcpy(&count, raw.data() + 8, 4);
    auto m = std::make_shared<Model>();
    struct Section { char tag[4]; uint32_t stride; uint64_t at, size; };
    if (count > 40 || 16 + 24ull * count > raw.size()) { why = "damaged"; return none; }
    for (uint32_t k = 0; k < count; ++k) {
        Section s;
        memcpy(&s, raw.data() + 16 + 24 * size_t(k), sizeof s);
        if (s.at > raw.size() || s.size > raw.size() - s.at) { why = "damaged"; return none; }
        const auto take = [&](auto& to) { using T = typename std::remove_reference_t<decltype(to)>::value_type; to.resize(size_t(s.size / sizeof(T))); if (!to.empty()) memcpy(to.data(), raw.data() + s.at, to.size() * sizeof(T)); };
        if (!memcmp(s.tag, "VERT", 4)) take(m->v); else if (!memcmp(s.tag, "INDX", 4)) take(m->i); else if (!memcmp(s.tag, "PART", 4)) take(m->part); else if (!memcmp(s.tag, "MATL", 4)) take(m->mat);
        else if (!memcmp(s.tag, "BONE", 4)) take(m->bone); else if (!memcmp(s.tag, "SPOT", 4)) take(m->spot); else if (!memcmp(s.tag, "CLIP", 4)) take(m->clip); else if (!memcmp(s.tag, "ROWS", 4)) take(m->rows);
        else if (!memcmp(s.tag, "SHPS", 4)) take(m->shapes); else if (!memcmp(s.tag, "PICS", 4)) take(m->pics);
    }
    if (!m->ready(clips_only)) { why = "damaged"; return none; }
    return m;
}
} }
