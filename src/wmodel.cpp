// Super weapon models, drawn in her hands on the effects overlay (fxdraw.cpp). Original designs built at start-up
// from boxes and lathed (turned) shapes, flat shaded with a key and a rim light, with glowing parts:
//   * plasma cannon: chunky. Gunmetal body, green energy coils down both sides, a ribbed barrel with a
//     glowing muzzle, a power pack at the back;
//   * nuke launcher: an olive launch tube with yellow hazard bands, a flared back end, a sight, and a mini-nuke
//     with fins sitting in the muzzle.
// Placement: the grip in her right hand (the hand joint's position, from the joint matrices the game keeps for the
// drawn pose), pointing where her right arm aims, upright. The shotgun meshes in her hands are swapped for bare
// hands while a super weapon is out (superweapon.cpp), so this is the gun she holds. Model units are world units
// (Lara is 762 tall); +z forward along the barrel, +y up, +x right; the grip is at the origin.
// No depth from the game: it is drawn over the scene (it is in her hands, close to the camera); its own faces are
// sorted back to front and back faces dropped.
#define NOMINMAX
#include <algorithm>
#include <cmath>
#include <vector>

#include "common.h"

namespace trmod {
namespace {

struct V3 { double x, y, z; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double k) { return {a.x * k, a.y * k, a.z * k}; }
double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 norm(V3 a) { const double l = std::sqrt(dot(a, a)); return l > 1e-9 ? a * (1.0 / l) : V3{0, 0, 0}; }

struct Col { uint8_t r, g, b; };
struct Tri { V3 v[3]; V3 n; Col c; bool glow; };
struct Light { V3 p; double rad; Col c; };   // a glowing spot drawn with the overlay's glow

std::vector<Tri> g_tris[3];
std::vector<Light> g_lights[3];
bool g_built = false;
size_t g_payload[3] = {0, 0, 0};   // the loaded round (mini-nuke) starts at this triangle
constexpr double kPi = 3.14159265358979323846;

void tri(std::vector<Tri>& m, V3 a, V3 b, V3 c, V3 n, Col col, bool glow) { m.push_back(Tri{{a, b, c}, n, col, glow}); }
void quad(std::vector<Tri>& m, V3 a, V3 b, V3 c, V3 d, V3 n, Col col, bool glow) {
    tri(m, a, b, c, n, col, glow);
    tri(m, a, c, d, n, col, glow);
}

// Axis-aligned box: centre, full size.
void box(std::vector<Tri>& m, V3 c, V3 s, Col col, bool glow = false) {
    const double x0 = c.x - s.x / 2, x1 = c.x + s.x / 2, y0 = c.y - s.y / 2, y1 = c.y + s.y / 2, z0 = c.z - s.z / 2, z1 = c.z + s.z / 2;
    quad(m, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, {1, 0, 0}, col, glow);
    quad(m, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0}, col, glow);
    quad(m, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {0, 1, 0}, col, glow);
    quad(m, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0, -1, 0}, col, glow);
    quad(m, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1}, col, glow);
    quad(m, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, {0, 0, -1}, col, glow);
}

// A shape turned around an axis parallel to z through (cx, cy): profile points (z, radius), closed ends where the
// radius is not 0.
void lathe(std::vector<Tri>& m, double cx, double cy, const double (*prof)[2], int n, int sides, Col col,
           bool glow = false, bool caps = true) {
    auto ring = [&](int i, int k) {
        const double a = k * 2.0 * kPi / sides;
        return V3{cx + std::cos(a) * prof[i][1], cy + std::sin(a) * prof[i][1], prof[i][0]};
    };
    for (int i = 0; i + 1 < n; ++i)
        for (int k = 0; k < sides; ++k) {
            const V3 a = ring(i, k), b = ring(i, k + 1), c = ring(i + 1, k + 1), d = ring(i + 1, k);
            const double am = (k + 0.5) * 2.0 * kPi / sides;
            const double dr = prof[i + 1][1] - prof[i][1], dz = prof[i + 1][0] - prof[i][0];
            const V3 nn = norm(V3{std::cos(am) * dz, std::sin(am) * dz, -dr});   // outward, tilted with the slope
            quad(m, a, b, c, d, nn, col, glow);
        }
    if (!caps) return;
    const V3 c0{cx, cy, prof[0][0]}, c1{cx, cy, prof[n - 1][0]};
    for (int k = 0; k < sides; ++k) {
        if (prof[0][1] > 0.5) tri(m, c0, ring(0, k + 1), ring(0, k), {0, 0, -1}, col, glow);
        if (prof[n - 1][1] > 0.5) tri(m, c1, ring(n - 1, k), ring(n - 1, k + 1), {0, 0, 1}, col, glow);
    }
}
void cyl(std::vector<Tri>& m, double cy, double z0, double z1, double r0, double r1, int sides, Col col, bool glow = false) {
    const double p[2][2] = {{z0, r0}, {z1, r1}};
    lathe(m, 0.0, cy, p, 2, sides, col, glow);
}

void build() {
    // ---- plasma cannon
    {
        auto& m = g_tris[1];
        const Col body{66, 72, 82}, dark{40, 43, 50}, metal{96, 100, 110}, green{110, 255, 140}, grip{32, 33, 36};
        box(m, {0, 55, 130}, {110, 120, 420}, body);                 // main body
        box(m, {0, 128, 110}, {70, 26, 270}, dark);                  // top housing
        box(m, {0, 145, 60}, {24, 14, 120}, metal);                  // carry rail
        for (int s : {-1, 1}) {
            box(m, {s * 58.0, 55, 130}, {8, 66, 250}, green, true);  // energy coils
            for (double z : {0.0, 65.0, 130.0, 195.0, 260.0}) box(m, {s * 61.0, 55, z}, {12, 82, 14}, dark);   // coil clamps
        }
        box(m, {0, 45, -130}, {124, 112, 100}, dark);                // power pack
        box(m, {0, 45, -181}, {80, 18, 4}, green, true);             // its glowing slit
        box(m, {0, 100, -130}, {90, 14, 70}, metal);
        const double barrel[4][2] = {{340, 54}, {360, 50}, {480, 46}, {500, 50}};
        lathe(m, 0.0, 55, barrel, 4, 10, metal);
        for (double z : {380.0, 425.0, 470.0}) cyl(m, 55, z, z + 12, 58, 58, 10, dark);   // barrel rings
        cyl(m, 55, 500, 503, 36, 36, 10, green, true);               // muzzle
        box(m, {0, -35, 0}, {36, 84, 44}, grip);                     // grip
        box(m, {0, -8, 52}, {30, 10, 70}, grip);                     // trigger guard
        box(m, {0, -18, 235}, {34, 64, 42}, grip);                   // fore grip
        g_lights[1] = {{{-58, 55, 130}, 140, green}, {{58, 55, 130}, 140, green}, {{0, 55, 505}, 90, green},
                       {{0, 45, -184}, 70, green}};
    }
    // ---- nuke launcher
    {
        auto& m = g_tris[2];
        const Col olive{92, 104, 62}, dark{52, 55, 50}, yellow{226, 186, 42}, grey{160, 162, 152}, black{30, 30, 30};
        cyl(m, 55, -220, 430, 50, 50, 12, olive);                    // launch tube
        cyl(m, 55, -292, -220, 76, 50, 12, dark);                    // flared back end
        cyl(m, 55, 300, 330, 54, 54, 12, yellow);                    // hazard bands
        cyl(m, 55, 330, 345, 54, 54, 12, black);
        cyl(m, 55, -205, -185, 54, 54, 12, yellow);
        cyl(m, 55, 420, 440, 60, 60, 12, dark);                      // muzzle ring
        box(m, {0, 118, 120}, {22, 30, 70}, dark);                   // sight
        box(m, {0, 136, 120}, {10, 8, 20}, Col{255, 60, 40}, true);  // its lamp
        box(m, {0, -30, 0}, {34, 84, 44}, dark);                     // grip
        box(m, {0, -2, 52}, {28, 10, 70}, dark);                     // trigger guard
        box(m, {0, -30, 220}, {34, 74, 40}, dark);                   // fore grip
        box(m, {0, 10, 110}, {60, 12, 300}, dark);                   // cradle under the tube
        g_payload[2] = m.size();                                     // from here: the mini-nuke itself
        const double nuke[7][2] = {{440, 18}, {462, 66}, {500, 80}, {545, 78}, {585, 62}, {614, 36}, {628, 10}};
        lathe(m, 0.0, 55, nuke, 7, 12, grey);                        // the mini-nuke
        const double nose[2][2] = {{628, 10}, {642, 0}};
        lathe(m, 0.0, 55, nose, 2, 12, yellow);
        cyl(m, 55, 505, 520, 81, 81, 12, yellow);                    // its band
        for (int s : {-1, 1}) {
            box(m, {s * 74.0, 55, 462}, {40, 5, 34}, dark);          // fins
            box(m, {0, 55 + s * 74.0, 462}, {5, 40, 34}, dark);
        }
        g_lights[2] = {{{0, 136, 120}, 40, Col{255, 60, 40}}};
    }
    g_built = true;
}

struct Pt { double sx, sy, depth; };
struct Face { Pt p[3]; double depth; uint32_t argb; };

// Opaque triangle into the premultiplied buffer (edge functions over the bounding box).
void fill(uint32_t* px, int w, int h, const Pt* p, uint32_t argb) {
    const double area = (p[1].sx - p[0].sx) * (p[2].sy - p[0].sy) - (p[2].sx - p[0].sx) * (p[1].sy - p[0].sy);
    if (std::fabs(area) < 0.01) return;
    const double s = area > 0 ? 1.0 : -1.0;
    int x0 = static_cast<int>(std::floor(std::min({p[0].sx, p[1].sx, p[2].sx})));
    int x1 = static_cast<int>(std::ceil(std::max({p[0].sx, p[1].sx, p[2].sx})));
    int y0 = static_cast<int>(std::floor(std::min({p[0].sy, p[1].sy, p[2].sy})));
    int y1 = static_cast<int>(std::ceil(std::max({p[0].sy, p[1].sy, p[2].sy})));
    x0 = std::max(x0, 0); y0 = std::max(y0, 0); x1 = std::min(x1, w - 1); y1 = std::min(y1, h - 1);
    for (int y = y0; y <= y1; ++y) {
        const double cy = y + 0.5;
        for (int x = x0; x <= x1; ++x) {
            const double cx = x + 0.5;
            const double e0 = ((p[1].sx - p[0].sx) * (cy - p[0].sy) - (p[1].sy - p[0].sy) * (cx - p[0].sx)) * s;
            const double e1 = ((p[2].sx - p[1].sx) * (cy - p[1].sy) - (p[2].sy - p[1].sy) * (cx - p[1].sx)) * s;
            const double e2 = ((p[0].sx - p[2].sx) * (cy - p[2].sy) - (p[0].sy - p[2].sy) * (cx - p[2].sx)) * s;
            if (e0 >= 0 && e1 >= 0 && e2 >= 0) px[static_cast<size_t>(y) * w + x] = argb;
        }
    }
}

}  // namespace

void wmodel_draw(uint32_t* px, int w, int h, const double eye_in[3], const double F_in[3], const double R_in[3],
                 const double U_in[3], double tan_w, double tan_h, const FxState& st, GlowFn glow) {
    if (!st.model || (st.sel != 1 && st.sel != 2)) return;
    if (!g_built) build();
    const V3 eye{eye_in[0], eye_in[1], eye_in[2]}, F{F_in[0], F_in[1], F_in[2]}, R{R_in[0], R_in[1], R_in[2]},
             U{U_in[0], U_in[1], U_in[2]};
    // gun frame in the world: forward = her right arm's aim, up = world up (engine y grows downward), no roll
    const V3 Zw = norm(V3{st.fwd[0], st.fwd[1], st.fwd[2]});
    if (dot(Zw, Zw) < 0.5) return;
    V3 up{0, -1, 0};
    up = norm(up - Zw * dot(up, Zw));
    if (dot(up, up) < 0.5) up = V3{1, 0, 0};
    const V3 Yw = up, Xw = cross(Zw, Yw);
    const ULONGLONG now = GetTickCount64();
    const double age = static_cast<double>(now - st.fire_ms);
    const double kick = age < 180.0 ? (1.0 - age / 180.0) : 0.0;   // recoil
    const V3 O = V3{st.hand_r[0], st.hand_r[1], st.hand_r[2]} + Zw * (25.0 - 70.0 * kick * kick) + Yw * (-20.0);
    const double sc = st.model_scale > 0.1 ? st.model_scale : 1.0;
    auto world = [&](V3 g) { return O + Xw * (g.x * sc) + Yw * (g.y * sc) + Zw * (g.z * sc); };
    auto project = [&](V3 wp, Pt& out) {
        const V3 d = wp - eye;
        out.depth = dot(d, F);
        if (out.depth < 30.0) return false;
        out.sx = (0.5 + 0.5 * dot(d, R) / (out.depth * tan_w)) * w;
        out.sy = (0.5 - 0.5 * dot(d, U) / (out.depth * tan_h)) * h;
        return true;
    };
    const V3 key = norm(F * -0.55 + U * 0.75 + R * -0.35);   // towards the light: from the camera's upper left
    const V3 rim = norm(F * 0.6 + U * 0.5);                   // from behind, above
    const double pulse = 0.75 + 0.25 * std::sin(now * 0.012);
    static std::vector<Face> faces;
    faces.clear();
    // the mini-nuke leaves the launcher when fired and is reloaded after a second (none left: empty launcher)
    const bool loaded = st.sel != 2 || (st.ammo > 0 && age > 1100.0);
    const size_t ntris = (st.sel == 2 && !loaded) ? g_payload[2] : g_tris[st.sel].size();
    for (size_t ti = 0; ti < ntris; ++ti) {
        const Tri& t = g_tris[st.sel][ti];
        Face f;
        V3 wv[3];
        bool ok = true;
        for (int i = 0; i < 3 && ok; ++i) { wv[i] = world(t.v[i]); ok = project(wv[i], f.p[i]); }
        if (!ok) continue;
        const V3 n = Xw * t.n.x + Yw * t.n.y + Zw * t.n.z;
        if (dot(n, eye - wv[0]) <= 0.0) continue;   // facing away
        double r, g, b;
        if (t.glow) {
            const double k = st.sel == 1 ? pulse + kick * 0.6 : pulse;
            r = t.c.r * k; g = t.c.g * k; b = t.c.b * k;
        } else {
            const double l = 0.30 + 0.62 * std::max(0.0, dot(n, key)) + 0.30 * std::max(0.0, dot(n, rim));
            r = t.c.r * l; g = t.c.g * l; b = t.c.b * l;
        }
        const int ri = std::min(255, static_cast<int>(r)), gi = std::min(255, static_cast<int>(g)), bi = std::min(255, static_cast<int>(b));
        f.argb = 0xFF000000u | (static_cast<uint32_t>(ri) << 16) | (static_cast<uint32_t>(gi) << 8) | static_cast<uint32_t>(bi);
        f.depth = (f.p[0].depth + f.p[1].depth + f.p[2].depth) / 3.0;
        faces.push_back(f);
    }
    std::sort(faces.begin(), faces.end(), [](const Face& a, const Face& b) { return a.depth > b.depth; });
    for (const Face& f : faces) fill(px, w, h, f.p, f.argb);
    // lights
    for (const Light& l : g_lights[st.sel]) {
        Pt p;
        if (!project(world(l.p), p)) continue;
        const double rad = l.rad / (p.depth * tan_h) * h * 0.5;
        const double a = (st.sel == 1 ? 0.45 * pulse + 0.5 * kick : (std::sin(now * 0.006) > 0 ? 0.6 : 0.15));
        glow(p.sx, p.sy, rad, l.c.r / 255.0, l.c.g / 255.0, l.c.b / 255.0, a);
    }
    if (kick > 0.0) {   // muzzle flash
        Pt p;
        if (project(world(V3{0, 55, st.sel == 1 ? 520.0 : 650.0}), p)) {
            const double rad = (st.sel == 1 ? 380.0 : 300.0) * kick / (p.depth * tan_h) * h * 0.5;
            if (st.sel == 1) glow(p.sx, p.sy, rad, 0.5, 1.0, 0.6, 0.9 * kick);
            else glow(p.sx, p.sy, rad, 1.0, 0.8, 0.5, 0.9 * kick);
        }
    }
}

}  // namespace trmod
