// See machine_show.h.
#define NOMINMAX
#include "machine_show.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

#include "city_address.h"
#include "machine_gl.h"
#include "machine_hand.h"
#include "machine_models.h"
#include "machine_paint.h"
#include "year_paint.h"
#include "model.h"

namespace trmod {
void log(const char* fmt, ...);
namespace show {
using namespace kit;
namespace {
using machgl::Part;
using exchange::Exchange;

struct Soft {
    float v = 0;
    bool set = false;
    void to(float t, float k) {
        if (!set) {
            v = t;
            set = true;
        }
        v += (t - v) * k;
    }
};
struct SoftPoint {
    V3 v;
    bool set = false;
    void to(V3 t, float k) {
        if (!set) {
            v = t;
            set = true;
        }
        v = v + (t - v) * k;
    }
};
struct State {
    bool ok = false;
    std::wstring dir;
    int mesh[model::kModels];
    int leaf = -1, cord = -1, house_cord = -1, loop = -1;
    std::map<std::string, std::pair<int, uint64_t>> picture;           // name -> number, what it was painted from
    hand::Shape hand[2][hand::kPoses];
    int skin[2][hand::kPoses], glove[2][hand::kPoses], hand_picture[2] = {-1, -1};
    int hand_state[2] = {0, 0};                                        // 0 not tried, 1 there, 2 not there
    double last = 0;
    int budget = 0;
    Soft lifted, house_lifted, key[12], house_key[12], button[2], deck_key[6], lid, needle, book, remote[24], press,
        hand_in, pager_up, remote_up;
    SoftPoint tip;
    float turn = 0;
    unsigned words_of = 0;
    int arm = -1, dark = -1, idle_cord = -1, flat[2] = {-1, -1}, tv = -1,
        shop_tv[3] = {-1, -1, -1}, shop_turn = 0;
    double tv_at = -1, shop_at = -1;
    teletext::Set other[2];                                            // the shop's other channels
    std::vector<Part> part;
    std::vector<machgl::Light> light;
} st;

uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); return h; }
uint64_t of(const std::wstring& s) {
    uint64_t h = 1469598103934665603ull;
    for (wchar_t c : s) h = (h ^ c) * 1099511628211ull;
    return h;
}
// A picture by name. Painted when what it shows has changed, but only so many in one frame: the rest wait their turn.
int picture(const std::string& name, uint64_t from, int w, int h, const std::function<void(paint::Canvas&)>& f,
    int cost = 1, bool mips = true) {
    auto it = st.picture.find(name);
    if (it != st.picture.end() && it->second.second == from) return it->second.first;
    if (st.budget <= 0) return it != st.picture.end() ? it->second.first : -1;
    st.budget -= cost;
    paint::Canvas c(w, h);
    f(c);
    int id = it != st.picture.end() ? it->second.first : -1;
    if (id < 0) id = machgl::picture(w, h, c.rgba().data(), mips); else machgl::repaint(id, c.rgba().data());
    st.picture[name] = {id, from};
    return id;
}
bool hands(bool gloves) {
    const int g = gloves ? 1 : 0;
    if (st.hand_state[g]) return st.hand_state[g] == 1;
    st.hand_state[g] = 2;
    for (int k = 0; k < hand::kPoses; ++k) {
        auto& s = st.hand[g][k];
        s = hand::load(st.dir.c_str(), gloves, hand::Pose(k));
        if (!s.ok) { log("machines: no hand in %ls\\ITEM", st.dir.c_str()); return false; }
        st.skin[g][k] = machgl::add(s.skin);
        st.glove[g][k] = s.glove.i.empty() ? -1 : machgl::add(s.glove);
        for (int q = 0; q < 2; ++q) {
            const int n = q ? s.glove_picture : s.skin_picture;
            if (!n || st.hand_picture[q] >= 0) continue;
            std::vector<uint32_t> px;
            int w = 0, h = 0;
            wchar_t path[600];
            swprintf_s(path, L"%ls\\TEX\\%d.DDS", st.dir.c_str(), n);
            if (dds_bc7_file(path, 1, &px, &w, &h) || dds_bc7_file(path, 0, &px, &w, &h))
                st.hand_picture[q] = machgl::picture(w, h, px.data());
        }
    }
    st.hand_state[g] = 1;
    return true;
}

struct Look { float sun = 1, sky = 1, air[3] = {0, 0, 0}; };
struct Stage {                                                         // puts parts into one place
    Mat m;
    double base[3];
    Look look;
    Part& put(int mesh, const Mat& at, int pic = -1, float glow = 0, float alpha = 1) {
        Part p;
        p.mesh = mesh;
        p.picture = pic;
        p.m = m * at;
        p.glow = glow;
        p.sun = look.sun;
        p.sky = look.sky;
        p.tint[3] = alpha;
        for (int k = 0; k < 3; ++k) { p.base[k] = base[k]; p.air[k] = look.air[k]; }
        st.part.push_back(p);
        return st.part.back();
    }
    Part& put(model::Id id, const Mat& at = Mat(), int pic = -1, float glow = 0) {
        return put(st.mesh[id], at, pic, glow);
    }
    void light(V3 p, float reach, float r, float g, float b, float size = 60) {
        machgl::Light l;
        const V3 q = m(p);
        l.p[0] = base[0] + q.x;
        l.p[1] = base[1] + q.y;
        l.p[2] = base[2] + q.z;
        l.reach = reach;
        l.rgb[0] = r;
        l.rgb[1] = g;
        l.rgb[2] = b;
        l.size = size;
        st.light.push_back(l);
    }
};
Stage stage(const Place& p) { Stage s; s.m = frame(p); s.base[0] = p.x; s.base[1] = p.y; s.base[2] = p.z; return s; }

// The eye in a place's own axes: what she wears or holds up goes with it.
struct Seen {
    V3 e, right, up, back;
    V3 at(float x, float y, float z) const { return e + right * x + up * y + back * z; }
};
Seen seen(const city::View& v, const Stage& g) {
    double o[3];
    city::lend(o);
    const float* r = v.rows;
    const float over = v.proj[5] < 0 ? -1.f : 1.f;                    // the game counts its picture's rows from the top
    const auto in = [&](V3 q) {
        return V3{g.m.m[0][0] * q.x + g.m.m[1][0] * q.y + g.m.m[2][0] * q.z,
            g.m.m[0][1] * q.x + g.m.m[1][1] * q.y + g.m.m[2][1] * q.z,
            g.m.m[0][2] * q.x + g.m.m[1][2] * q.y + g.m.m[2][2] * q.z};
    };
    return {in({float(r[3] - o[0] - g.base[0]), float(o[1] - r[7] - g.base[1]), float(r[11] - o[2] - g.base[2])}),
        in({r[0], -r[1], r[2]}), in({r[4] * over, -r[5] * over, r[6] * over}), in({r[8], -r[9], r[10]})};
}
Mat held(const Seen& s, V3 at) {                                       // axes of the picture: right, up, towards us
    Mat m;
    const V3 c[3] = {s.right, s.up, s.back};
    for (int k = 0; k < 3; ++k) { m.m[0][k] = c[k].x; m.m[1][k] = c[k].y; m.m[2][k] = c[k].z; }
    m.t = s.at(at.x, at.y, at.z);
    return m;
}
int coin_mesh(int c) {
    return st.mesh[c == exchange::C20 || c == exchange::C50 || c == exchange::C50new ? model::COIN_SEVEN : model::COIN];
}
float coin_size(int c) {
    static const float r[] = {5.6f, 5.3f, 4.65f, 6.5f, 5.9f, 4.9f};
    return r[c >= 0 && c < 6 ? c : 0];
}
int coin_picture(int c) {
    return picture("coin" + std::to_string(c), 1, 128, 128, [c](paint::Canvas& q) { paint::coin(q, c); });
}
int card_picture(int k) {
    return picture("card" + std::to_string(k), 1, 512, 324, [k](paint::Canvas& q) { paint::card(q, k); }, 2);
}
int card_back(int units) {
    const int u = (std::max)(0, units) / 5;
    return picture("back" + std::to_string(u), 1, 512, 324,
        [u](paint::Canvas& q) { paint::card_back(q, u * 5, u > 20 ? 200 : 100); });
}
int cassette_picture(const Exchange& x, int which, int side) {
    const std::wstring l = tape::label(x, (which - 1) * 2 + side);
    return picture("tape" + std::to_string(which) + (side ? "b" : "a"), of(l) + 1, 392, 178,
        [&](paint::Canvas& q) { paint::cassette(q, l, which - 1, side); });
}
int keys_picture(int i) {
    return picture("key" + std::to_string(i), 1, 64, 60, [i](paint::Canvas& q) {
        static const wchar_t* const n[12] = {L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"*", L"0", L"#"};
        q.text(
            n[i], L"Arial", i == 9 ? 66.f : 50.f, 0xFF101416, 0, i == 9 ? 4.f : 2.f, 64, paint::Canvas::CENTRE, true);
    });
}

void pick(const Show& s, const city::View& v, float dt) {
    const float k = 1 - std::exp(-dt * 16), slow = 1 - std::exp(-dt * 7);
    st.lifted.to(s.lifted ? 1.f : 0.f, 1 - std::exp(-dt * 8.5f));
    st.house_lifted.to(s.house_lifted ? 1.f : 0.f, 1 - std::exp(-dt * 8.5f));
    for (int i = 0; i < 12; ++i) {
        st.key[i].to(s.key == i ? 1.f : 0.f, 1 - std::exp(-dt * 40));
        st.house_key[i].to(s.house_key == i ? 1.f : 0.f, 1 - std::exp(-dt * 40));
    }
    for (int i = 0; i < 2; ++i) st.button[i].to(s.button == i ? 1.f : 0.f, 1 - std::exp(-dt * 40));
    for (int i = 0; i < 6; ++i) st.deck_key[i].to(s.deck_keys >> i & 1 ? 1.f : 0.f, 1 - std::exp(-dt * 34));
    for (int i = 0; i < 24; ++i) st.remote[i].to(s.remote_key == i ? 1.f : 0.f, 1 - std::exp(-dt * 40));
    st.lid.to(s.lid, k);
    st.needle.to(s.needle, k);
    st.book.to(s.book, slow);
    st.press.to(s.hand.press, 1 - std::exp(-dt * 30));
    st.tip.to(s.hand.tip, 1 - std::exp(-dt * 13));
    st.hand_in.to(s.hand.there ? 1.f : 0.f, slow);
    st.pager_up.to(s.pager_up ? 1.f : 0.f, slow);
    (void)v;
}

// A right hand at a place's point; what it holds goes along.
void draw_hand(Stage& g, const Show& s, const Seen& eye, V3 at, HandPose pose, int holds, float in, float aside) {
    if (in < .02f || !hands(s.gloves)) return;
    const int b = s.gloves ? 1 : 0;
    const hand::Pose p = pose == POINT   ? hand::POINT
                         : pose == GRIP  ? hand::GRIP
                         : pose == FLAT  ? hand::FLAT
                         : pose == PINCH ? hand::PINCH
                                         : hand::REST;
    const auto& h = st.hand[b][p];
    const Mat turn = ry(.34f + aside) *
                     rx(p == hand::PINCH   ? .55f
                         : p == hand::GRIP ? .1f
                                           : .78f) *
                     rz(p == hand::POINT    ? -.42f
                         : p == hand::PINCH ? -.75f
                         : p == hand::GRIP  ? -1.35f
                                            : -.15f);
    const V3 root = p == hand::GRIP ? h.grip : h.tip;
    const Mat m = move(at + V3{60, -150, 70} * (1 - in)) * turn * move(root * -1.f);
    g.put(st.skin[b][p], m, st.hand_picture[0]);
    if (st.glove[b][p] >= 0) g.put(st.glove[b][p], m, st.hand_picture[1]);
    machgl::change(st.arm, hand::arm(h, m, eye.at(78, -165, -8), s.gloves));
    g.put(st.arm, Mat(), st.hand_picture[0]);
    const int what = holds & 255, which = holds >> 8 & 255, side = holds >> 16 & 1;
    if (what == 1)
        g.put(coin_mesh(which), move(at + V3{-1, 1, -4}) * rz(1.5708f) * scale(coin_size(which)), coin_picture(which));
    if (what == 2) g.put(model::CARD, move(at + V3{-2, 1, -14}) * rx(-1.45f), card_picture(which));
    if (what == 3 && s.x)
        g.put(model::CASSETTE, move(at + V3{-8, 4, -8}) * rx(-.5f), cassette_picture(*s.x, which, side));
    if (what == 4) g.put(model::PENCIL, move(at) * rx(-1.2f) * move({0, -24, 0}));
}

void box(const Show& s, const Show::Box& b, bool used, const city::View& v, float dt) {
    Stage g = stage(b.at);
    const float lit = b.light ? 1.f : 0.f;
    const double dx = b.at.x - v.rows[3], dz = b.at.z - v.rows[11];
    (void)dx; (void)dz;
    g.put(model::BOX);
    const int sign = picture("sign", 1, 1024, 230, [](paint::Canvas& q) { paint::sign(q, true); });
    const int side = picture("side", 1, 1024, 230, [](paint::Canvas& q) { paint::sign(q, false); });
    g.put(model::BOX_SIGN, Mat(), sign, .42f + .75f * v.lamps - .22f * v.night);
    g.put(model::BOX_SIDE_SIGN, Mat(), side, .42f + .75f * v.lamps - .22f * v.night);
    g.put(model::BOX_DOOR, move({-170, 0, 190}) * ry(-1.75f * b.door));
    Part& shade = g.put(st.mesh[model::BOX_SHADE], move({0, 1.2f, 0}) * scale(430, 1, 430));
    shade.tint[3] = .52f;
    const float noon = 1 - v.night;
    g.look = {.55f, .80f,
        {.006f + .036f * lit + .26f * noon, .006f + .035f * lit + .263f * noon, .006f + .030f * lit + .257f * noon}};
    g.put(model::BOX_INSIDE);
    g.put(model::BOX_LAMP, Mat(), -1, .35f * (1 - v.night) + 5.5f * lit);
    if (b.light) g.light({0, 900, 20}, 1500, 1.25f, 1.17f, .98f, 230);
    const Mat phone = move({model::kPhoneX, model::kPhoneY, model::kPhoneZ});
    g.put(model::PHONE, phone);
    const int number = 200 + b.index;
    g.put(model::PHONE_FACE, phone,
        picture(
            "face" + std::to_string(number), 1, 1120, 1520,
            [number](paint::Canvas& q) {
                paint::Canvas& c = q;
                paint::phone_face(c, number);
            },
            2));
    const float up = used ? st.lifted.v : 0;
    // The receiver: on its hook, or at her ear, which one feels at the left edge of the eye.
    const V3 hook = model::kHook;
    const Mat rest = phone * move(hook), ear = held(seen(v, g), {-96, -32, -92}) * ry(1.05f) * rz(.36f) * rx(.30f);
    Mat at = rest;
    if (up > .001f) {
        const float e = up * up * (3 - 2 * up);
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) at.m[i][k] = rest.m[i][k] * (1 - e) + ear.m[i][k] * e;
        for (int k = 0; k < 3; ++k) {
            V3 q = unit({at.m[0][k], at.m[1][k], at.m[2][k]});
            at.m[0][k] = q.x;
            at.m[1][k] = q.y;
            at.m[2][k] = q.z;
        }
        at.t = lerp(rest.t, ear.t, e) + V3{0, 26 * std::sin(e * 3.1416f), 40 * std::sin(e * 3.1416f)};
    }
    g.put(model::RECEIVER, at);
    g.put(model::PHONE_HOOK, phone * move({-46, 63 + 3 * up, 52 + 3 * up}));
    const V3 root = phone({-46, -104, 24}), end = at({0, -60, 7});
    if (used || st.cord < 0)
        machgl::change(st.cord, model::cord(root, {0, -1, .15f}, end, at.turn({0, -1, 0}), 26, true));
    if (used) g.put(st.cord, Mat());
    else {
        if (st.idle_cord < 0)
            machgl::change(st.idle_cord, model::cord(phone({-46, -104, 24}), {0, -1, .15f},
                                             (phone * move(hook))({0, -60, 7}), {0, -1, 0}, 26, true));
        g.put(st.idle_cord, Mat());
    }
    // Keys and buttons.
    for (int i = 0; i < 12; ++i) {
        const V3 k = model::key_place(i);
        g.put(model::PHONE_KEY, phone * move({k.x, k.y, k.z - 2.1f * (used ? st.key[i].v : 0)}), keys_picture(i));
    }
    for (int i = 0; i < 2; ++i) {
        const V3 k = i ? model::kLoud : model::kEject;
        g.put(model::PHONE_BUTTON, phone * move({k.x, k.y, k.z - 2 - 1.8f * (used ? st.button[i].v : 0)}));
    }
    g.put(model::PHONE_FLAP, phone * move({29, -53, model::kFace + 5}) * rx(used && s.tray ? -.35f : -.06f));
    std::string f = used ? s.figures : "";
    const bool dark = used && s.flash && std::fmod(st.last, .9) > .55;
    g.put(model::PHONE_DISPLAY, phone * move({22, 72, model::kFace + 2.4f}),
        picture(
            used ? "figures" : "blank", used ? std::hash<std::string>()(f) * 2 + dark : 1, 272, 72,
            [&](paint::Canvas& q) { paint::figures(q, f.c_str(), dark, 0xFF7CFFB0); }, 0, false),
        .9f);
    if (s.x) {
        const Exchange& x = *s.x;
        const int i = b.index;
        g.put(model::NOTICE, move({-66, 905, -174}) * scale(172, 110, 1),
            picture("notice" + std::to_string(i), 1, 560, 616, [&](paint::Canvas& q) { paint::notice(q, x, i); }, 2));
        const auto& at_ = x.boxes[size_t((std::min)(i, int(x.boxes.size()) - 1))];
        const float px = at_.x, pz = at_.z;
        g.put(model::POSTER, move({114, 760, -173}) * scale(104, 148, 1),
            picture(
                "plan" + std::to_string(i), 1, 720, 1024, [&](paint::Canvas& q) { paint::plan(q, px, pz, 92, true); },
                3));
        for (int k = 0; k < 3; ++k) {
            const int a = (i * 3 + k * 2 + 1) % 6;
            g.put(model::ADVERT,
                move({-179.f, 590.f + 86.f * float(k % 2), -80.f + 96.f * float(k)}) * ry(1.5708f) *
                    rz(.05f * float((a * 7) % 5 - 2)) * scale(84, 58, 1),
                picture("advert" + std::to_string(a), 1, 420, 290, [a](paint::Canvas& q) { paint::advert(q, a); }));
        }
    }
    // The directory stands in its rack; what is behind it shows when it is tipped forward.
    const V3 book = model::kBook;
    const float tip = used ? st.book.v : 0;
    if (!used || s.where != AT_BOOK)
        g.put(model::DIRECTORY, move({book.x, model::kShelfY, book.z + 6}) * rx(.10f + tip * 1.32f) * move({0, 63, 0}),
            picture("cover", 1, 640, 896, [](paint::Canvas& q) { paint::cover(q); }, 2));
    if (!used) return;
    const Mat shelf = move({0, model::kShelfY, model::kShelfZ});
    if (s.behind == 1)
        g.put(model::CASSETTE, move({book.x - 4, model::kShelfY + 20, -170}) * rz(.12f),
            s.x ? cassette_picture(*s.x, 2, 0) : -1);
    if (s.behind == 2)
        g.put(model::CARD, move({book.x, model::kShelfY + 24, -171}) * rz(-.14f) * scale(1.2f),
            card_picture(exchange::kPictures));
    if (s.behind == 3)
        g.put(model::CASSETTE, move({book.x, model::kShelfY + 18, -170}) * rz(-.08f),
            s.x && s.x->s.keep_books
                ? cassette_picture(*s.x, (s.x->s.keep_books - 1) / 2 + 1, (s.x->s.keep_books - 1) & 1)
                : -1);
    for (int i = 0; i < 8; ++i)
        if (s.coins[i] >= 0) {
            const int c = s.coins[i];
            const float r = coin_size(c);
            g.put(coin_mesh(c),
                shelf * move({-140 + 15.5f * float(i), r * .14f + .1f, 26 + float((i * 5) % 4) * 1.2f}) *
                    ry(float(i) * 1.7f) * scale(r),
                coin_picture(c));
        }
    for (int i = 0; i < 4; ++i)
        if (s.cards[i])
            g.put(model::CARD,
                shelf * move({12.f + 11.f * float(i), .3f + .4f * float(i), 26.f + 2.f * float(i)}) * rx(-1.5708f) *
                    rz(.12f - .09f * float(i)),
                card_picture(s.cards[i]));
    if (s.card_in)
        g.put(model::CARD, phone * move({14, -33.1f, model::kFace + 9}) * rx(-1.5708f), card_picture(s.card_in));
    for (int i = 0; i < s.tray && i < 5; ++i)
        g.put(coin_mesh(exchange::C10),
            phone * move({14.f + 7.5f * float(i), -85.f, model::kFace + 4.f}) * rx(.5f) * ry(float(i)) *
                scale(coin_size(exchange::C10)),
            coin_picture(exchange::C10));
    if (s.where == AT_BOOK && s.x) {    // open on the shelf, propped against the telephone's foot
        const Exchange& x = *s.x;
        const int pages = paint::directory_pages(x);
        const Mat open_ = move({20, model::kShelfY + 58, -92}) * rx(-.62f);
        const auto page = [&](int n) {
            return n >= 0 && n < pages ? picture(
                                             "page" + std::to_string(n), 1, 736, 1040,
                                             [&, n](paint::Canvas& q) { paint::directory(q, x, n); }, 3)
                                       : -1;
        };
        st.turn += (s.turning - st.turn) * (1 - std::exp(-dt * 9));
        g.put(st.mesh[model::DIRECTORY], open_ * move({0, 0, -9}) * scale(1.98f, 1.03f, .55f),
            picture("cover", 1, 640, 896, [](paint::Canvas& q) { paint::cover(q); }, 2));
        int* const flat = st.flat;
        if (flat[0] < 0) { machgl::change(flat[0], model::leaf(0)); machgl::change(flat[1], model::leaf(1)); }
        const float t = st.turn;
        const int left = s.page;
        if (std::fabs(t) < .02f) { g.put(flat[1], open_, page(left)); g.put(flat[0], open_, page(left + 1)); }
        else {
            const bool on = t > 0;                                      // on: the right leaf goes over to the left
            const float a = std::fabs(t);
            g.put(flat[1], open_, page(on ? left : left - 2)); g.put(flat[0], open_, page(on ? left + 3 : left + 1));
            const float way = on ? a : 1 - a;
            machgl::change(st.leaf, model::leaf((std::min)(.98f, (std::max)(.02f, way))));
            g.put(st.leaf, open_ * move({0, 0, .5f}),
                page(on ? (way < .5f ? left + 1 : left + 2) : (way < .5f ? left - 1 : left)));
        }
    } else st.turn = 0;
}

// The lodging: her own room on Bankside. Its frame has the window at -z; outside is the river.
void room(const Show& s, const city::View& v, float dt) {
    Stage g = stage(s.room);
    const float day = (1 - v.night) * (1 - .35f * v.rain), lamp = .25f + .75f * v.lamps;
    g.look.sun = 0; g.look.sky = 0;
    const float a[3] = {
        .23f * day + .060f * lamp + .012f, .24f * day + .048f * lamp + .013f, .25f * day + .034f * lamp + .016f};
    for (int k = 0; k < 3; ++k) g.look.air[k] = a[k];
    g.light({150, 330 + 205, -505}, 1500, 2.1f * lamp, 1.42f * lamp, .72f * lamp, 90);      // the lamp on the table
    if (day > .02f) g.light({0, 760, -590}, 2200, 1.1f * day, 1.22f * day, 1.38f * day, 420);
    g.light({-690, 180, 190}, 900, .55f, .16f, .04f, 70);                                       // the gas fire
    g.put(model::ROOM);
    g.put(model::ROOM_WALLS, Mat(), picture("paper", 1, 512, 512, [](paint::Canvas& q) { paint::wallpaper(q); }, 2));
    g.put(model::ROOM_CURTAIN);
    const Mat table = move({0, 330, -430});
    g.put(model::TABLE, table);
    g.put(model::LAMP_STAND, table * move({188, 0, -95}));
    g.put(model::LAMP_SHADE, table * move({188, 0, -95}), -1, 1.6f * lamp);
    // ---- the calendar beside the window, the clock on the table
    {
        const Mat c = move(model::kCalendar);
        const auto page = [&](int day) {
            return picture("day" + std::to_string(day % 3), uint64_t(day) + 1, 512, 680, [day](paint::Canvas& q) { paint::day_page(q, day); }, 2);
        };
        g.put(model::CAL_BACK, c, picture("calendar", 1, 512, 888, [](paint::Canvas& q) { paint::calendar(q); }, 2));
        const float left = 2.5f + 15.f * float(365 - s.day) / 365;
        g.put(model::CAL_BLOCK, c * move({0, 0, 3 - 3 * left}) * scale(1, 1, left));
        g.put(model::CAL_PAGE, c * move({0, 0, 3.6f + left}), page(s.day));
        if (s.torn >= 0 && s.torn_age < 1.5f) {                      // over her hand, down past the skirting board
            const float t = s.torn_age, up = (std::min)(1.f, t / .32f), fall = (std::max)(0.f, t - .30f);
            g.put(model::CAL_PAGE, c * move({30 * up + 60 * fall, 24 * up - 520 * fall * fall, 6 + left + 40 * up + 90 * fall}) *
                rz(-.25f * up - .9f * fall) * rx(-.9f * up - 2.2f * fall), page(s.torn));
        }
        const Mat k = table * move(model::kAlarm) * ry(-.30f);
        g.put(model::ALARM, k);
        g.put(model::ALARM_FACE, k, picture("alarm", uint64_t(s.clock * 60) * 1500 + uint64_t(s.alarm * 60) + 1, 256, 256, [&](paint::Canvas& q) { paint::alarm(q, s.clock, s.alarm); }, 0));
    }
    // ---- television
    if (s.set[0] && s.x) {
        const bool recorder = s.set[0]->film >= 0;
        const Mat foot = table * move(model::kTv) * ry(.34f), t = recorder ? foot * move({0, 30, 0}) : foot;
        if (recorder) {
            g.put(model::VIDEO, foot);
            // It has said twelve o'clock since the shop; while the tape runs it counts.
            const int at = s.set[0]->video() && s.set[0]->on ? int(s.set[0]->film_at) : -1;
            const int blink = at < 0 && std::fmod(st.last, 1.) > .6;
            g.put(model::VIDEO_CLOCK, foot * move({25, 17.5f, 85.6f}), picture("video", uint64_t(at + 2) * 2 + uint64_t(blink), 152, 48, [at, blink](paint::Canvas& q) {
                q.box(0, 0, 152, 48, 0xFF04100C);
                wchar_t c[12] = L"12:00";
                if (at >= 0) swprintf_s(c, L"%02d:%02d", at / 60 % 60, at % 60);
                if (!blink) q.text(c, L"Consolas", 44, 0xFF58F0B0, 0, -2, 152, paint::Canvas::CENTRE, true);
            }, 0), 1.1f);
        }
        g.put(model::TV, t);
        static std::vector<uint32_t> px(size_t(teletext::kWide) * teletext::kHigh);
        int& pic = st.tv;
        double& painted = st.tv_at;
        if (pic < 0) pic = machgl::picture(teletext::kWide, teletext::kHigh, nullptr, false);
        if (st.last - painted > .04 || painted > st.last) {
            painted = st.last;
            s.set[0]->paint(*s.x, px.data());
            machgl::repaint(pic, px.data());
        }
        const bool on = s.set[0]->on;
        g.put(model::TV_SCREEN, t * move({0, 103, 89}), on ? pic : -1, on ? 1.f : 0.f);
        if (on) { const V3 q = t({0, 103, 150}); g.light(q, 520, .20f, .26f, .38f, -70); }
        const Mat lies = table * move(model::kRemote) * ry(.28f), held = remote_held();
        Mat r = lies;
        st.remote_up.to(s.remote_up ? 1.f : 0.f, 1 - std::exp(-dt * 7));
        if (const float e = st.remote_up.v; e > .001f) {
            for (int i = 0; i < 3; ++i)
                for (int k = 0; k < 3; ++k) r.m[i][k] = lies.m[i][k] * (1 - e) + held.m[i][k] * e;
            r.t = lerp(lies.t, held.t, e);
        }
        g.put(model::REMOTE, r);
        for (int i = 0; i < 20; ++i) {
            const int c = i % 4, w = i / 4;
            Part& p = g.put(model::REMOTE_KEY,
                r * move({-8.2f + 5.5f * float(c), 6.6f - 1.4f * st.remote[i].v, -28 + 8.2f * float(w)}));
            if (i < 4) {
                static const float k[4][3] = {{2.6f, .35f, .3f}, {.4f, 1.9f, .5f}, {2.6f, 2.1f, .3f}, {.4f, .9f, 2.8f}};
                for (int j = 0; j < 3; ++j) p.tint[j] = k[i][j];
            } else if (st.remote_up.v > .1f) {                          // worn, but it can be read in the hand
                static const wchar_t* const n[16] = {L"1", L"2", L"3", L"TEXT", L"4", L"5", L"6", L"HOLD", L"7", L"8",
                    L"9", L"REV", L"SIZE", L"0", L"MIX", L"OFF"};
                const int k = i - 4;
                g.put(model::POSTER,
                    r * move({-8.2f + 5.5f * float(c), 8.5f - 1.4f * st.remote[i].v, -28 + 8.2f * float(w)}) *
                        rx(-1.5708f) * scale(4.9f, 3.7f, 1),
                    picture("remote" + std::to_string(k), 1, 128, 96, [k](paint::Canvas& q) {
                        q.box(0, 0, 128, 96, 0xFF3A3E43);
                        const bool word = n[k][1] != 0;
                        q.text(n[k], L"Arial", word ? 40.f : 78.f, 0xFFF2F0E8, 0, word ? 26.f : 4.f, 128,
                            paint::Canvas::CENTRE, true);
                    }));
            }
        }
    }
    // ---- telephone and answerphone
    const Mat h = table * move(model::kHouse) * ry(.22f);
    g.put(model::HOUSE_PHONE, h);
    for (int i = 0; i < 12; ++i)
        g.put(model::HOUSE_KEY,
            h * rx(.16f) *
                move({-17 + 17.f * float(i % 3), 20.6f - 2 * st.house_key[i].v, -1.5f + 11.6f * float(i / 3)}),
            keys_picture(i));
    {
        const float up = st.house_lifted.v, e = up * up * (3 - 2 * up);
        const Mat rest = h * move({0, 34, -36}) * rx(1.5708f),
                  ear = held(seen(v, g), {-92, -26, -96}) * ry(1.1f) * rz(1.2f);
        Mat at = rest;
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) at.m[i][k] = rest.m[i][k] * (1 - e) + ear.m[i][k] * e;
        for (int k = 0; k < 3; ++k) {
            const V3 q = unit({at.m[0][k], at.m[1][k], at.m[2][k]});
            at.m[0][k] = q.x;
            at.m[1][k] = q.y;
            at.m[2][k] = q.z;
        }
        at.t = lerp(rest.t, ear.t, e);
        g.put(model::HOUSE_RECEIVER, at);
        machgl::change(st.house_cord,
            model::cord(h({-44, 10, -20}), {-1, .1f, 0}, at({-52, 0, 7}), at.turn({-1, 0, 0}), 40, false));
        g.put(st.house_cord, Mat());
    }
    const Mat an = table * move(model::kAnswer) * ry(-.05f);
    g.put(model::ANSWER, an);
    const bool blink = s.unheard && !s.answer_plays && std::fmod(st.last, .45 * (s.unheard + 2)) < .45 * s.unheard &&
                       std::fmod(st.last, .45) < .22;
    g.put(model::ANSWER_LAMP, an * rx(.10f) * move({36, 20, 16}), -1, s.answer_plays || blink ? 5.f : .05f);
    for (int i = 0; i < 3; ++i) g.put(model::ANSWER_KEY, an * rx(.10f) * move({-34 + 24.f * float(i), 19.4f, 24}));
    char n[4];
    snprintf(n, sizeof n, "%d", s.unheard);
    g.put(model::ANSWER_FIGURE, an * rx(.10f) * move({36, 20.4f, 2}),
        picture(
            "count", uint64_t(s.unheard) + 1, 176, 112,
            [&](paint::Canvas& q) { paint::figures(q, n, false, 0xFFFF4030); }, 0),
        1.2f);
    if (s.x) {
        // What Mrs Pell has written down for her.
        g.put(model::SHEET, an * move({2, .6f, 62}) * ry(.08f) * rx(-1.5708f) * scale(84, 52, 1),
            picture("sheet", s.ko + 1, 672, 416, [&](paint::Canvas& q) {
                paint::sheet(q, L"Miss Croft",
                    {L"Your number is 960113.", L"From a box: ring it, press 7,", L"and it says its messages to you.",
                        L"The pager is 4712. Keep it dry.", L"Change in the dish.  D.P."},
                    true);
            }));
        // ---- dish, pager, jar
        const Mat d = table * move(model::kDish);
        g.put(model::DISH, d);
        if (s.dish)
            for (int i = 0; i < 9; ++i) {
                static const int c[] = {1, 1, 2, 5, 1, 3, 2, 0, 1};
                const float w = float(i) * 2.4f, r = 5.f + float(i % 3) * 8.f;
                g.put(coin_mesh(c[i]),
                    d * move({std::cos(w) * r, 7.5f + r * .22f, std::sin(w) * r}) * rz(-std::cos(w) * .3f) *
                        rx(std::sin(w) * .3f) * ry(w) * scale(coin_size(c[i])),
                    coin_picture(c[i]));
            }
        g.put(model::JAR, table * move({322, 0, -40}));
        for (int i = 0; i < 3; ++i)
            g.put(model::PENCIL,
                table * move({322 + 5.f * float(i - 1), 48, -40}) * rz(.16f * float(1 - i)) * rx(.1f * float(i)));
        if (s.pager_there) {
            const Mat p = table * move(model::kPagerAt) * ry(-.4f) * move({0, 4, 0}) * rx(-1.5708f);
            g.put(model::PAGER, p);
            g.put(model::PAGER_FACE, p,
                picture(
                    "idle", uint64_t(s.x->now.stamp()) + 1, 464, 176,
                    [&](paint::Canvas& q) { paint::pager(q, *s.x, L"", 0, false, 0, 1); }, 0));
            for (int i = 0; i < 2; ++i) g.put(model::PAGER_KEY, p * move({-8 + 7.f * float(i), -5.8f, 4}));
        }
    }
    // ---- the recorder
    const Mat r = table * move(model::kDeck) * ry(-.24f);
    g.put(model::DECK, r, picture("scale", 1, 728, 88, [](paint::Canvas& q) {
        const float w = 728;
        for (int i = 0; i <= 40; ++i) {
            const float x = 24 + (w - 48) * float(i) / 40;
            q.line(x, i % 5 ? 30.f : 22.f, x, 44, 0xFFE8E2D0, i % 5 ? 1.6f : 2.6f);
        }
        static const wchar_t* const n[] = {L"88", L"92", L"96", L"100", L"104", L"108"};
        for (int i = 0; i < 6; ++i)
            q.text(
                n[i], L"Arial", 20, 0xFFE8E2D0, 24 + (w - 48) * float(i) / 5 - 30, 50, 60, paint::Canvas::CENTRE, true);
        q.text(L"FM  MHz", L"Arial", 15, 0xFFE8A040, 4, 2, 120, paint::Canvas::LEFT, true);
    }));
    static const float keyx[6] = {-50, -30, -10, 10, 30, 50};
    for (int i = 0; i < 6; ++i) {
        Part& p = g.put(model::DECK_KEY,
            r * move({keyx[i], 128 - 5.5f * st.deck_key[i].v, 1}) * rx(.05f + .10f * st.deck_key[i].v));
        if (i == 0) {
            p.tint[0] = 1.25f;
            p.tint[1] = .34f;
            p.tint[2] = .28f;
        }
    }
    const Mat well = r * move({0, 20, 31}), swing = well * rx(st.lid.v * .55f);
    if (s.cassette && s.x) {
        const Mat c = swing * move({0, 26, -1.5f});
        g.put(model::CASSETTE, c, cassette_picture(*s.x, s.cassette, s.cassette_side));
        for (int k = 0; k < 2; ++k) {
            const float rad = (k ? s.reels.right : s.reels.left) * 4.34f;
            g.put(model::REEL,
                c * move({k ? 9.2f : -9.2f, .4f, 1.2f}) * scale((std::min)(rad, 6.6f), (std::min)(rad, 6.6f), .6f));
            Part& hub = g.put(model::REMOTE_KEY, c * move({k ? 9.2f : -9.2f, .4f, 2.9f}) *
                                                     rz(-(k ? s.reels.right_turn : s.reels.left_turn)) * rx(1.5708f) *
                                                     scale(.72f, .25f, .34f));
            hub.tint[0] = hub.tint[1] = hub.tint[2] = 6;
        }
    }
    g.put(model::DECK_LID, swing * move({0, 0, 3}));
    if (s.loose > .05f) {                                               // what it chewed
        std::vector<V3> p;
        for (int i = 0; i <= 60; ++i) {
            const float t = float(i) / 60, w = t * 19;
            p.push_back({-20 + 40 * t + 9 * std::sin(w * 1.3f) * s.loose / 6,
                10 - (14 + 8 * std::sin(w)) * std::sin(t * 3.1416f) * s.loose / 6,
                8 + 10 * std::sin(t * 3.1416f) * s.loose / 6 + 4 * std::cos(w)});
        }
        Mesh m;
        m.with({0x4A2C1C, .3f, 0, PLAIN}).tube(p, .9f, 4);
        machgl::change(st.loop, m);
        g.put(st.loop, well);
    }
    g.put(model::DECK_NEEDLE, r * move({-106 + 172 * st.needle.v, 102, 31}), -1, 2.2f);
    g.put(model::DECK_KNOB, r * move({88, 102, 30}) * rz(-2.4f * st.needle.v));
    g.put(st.mesh[model::DECK_KNOB], r * move({110, 102, 30}) * rz(2 - 4 * s.volume) * scale(.62f));
    char digits[8];
    snprintf(digits, sizeof digits, "%03d", s.reels.counter);
    g.put(model::DECK_COUNTER, r * move({0, 82, 30.6f}),
        picture(
            "counter", uint64_t(s.reels.counter) + 1, 176, 64,
            [&](paint::Canvas& q) {
                q.box(0, 0, 176, 64, 0xFF101010);
                for (int i = 0; i < 3; ++i) {
                    q.box(8 + 55.f * float(i), 6, 50, 52, i == 2 ? 0xFFE8E2D0 : 0xFF202020);
                    q.text(std::wstring(1, wchar_t(digits[i])), L"Arial", 42, i == 2 ? 0xFF101010 : 0xFFF0EAD8,
                        8 + 55.f * float(i), 7, 50, paint::Canvas::CENTRE, true);
                }
            },
            0));
    Part& red = g.put(
        model::ANSWER_LAMP, r * move({-26, 84, 30}) * rx(1.5708f) * scale(.8f), -1, s.recording ? 6.f : .03f);
    (void)red;
    if (s.x)
        for (int i = 0; i < 3; ++i)
            if (s.lying[i]) {
                const int c = s.lying[i] & 255, side = s.lying[i] >> 8;
                g.put(model::CASSETTE,
                    table * move({-18.f + 52.f * float(i), 2.4f, 128.f - 6.f * float(i)}) * ry(.2f - .18f * float(i)) *
                        rx(-1.5708f),
                    cassette_picture(*s.x, c, side));
            }
    (void)dt;
}

void shop(const Show& s, const city::View& v) {
    Stage g = stage(s.shop);
    const float glow = .55f + .75f * v.lamps;
    g.put(model::SHOP);
    g.put(model::SHOP_SIGN, Mat(),
        picture(
            "shop", 1, 1536, 128,
            [](paint::Canvas& q) { paint::fascia(q, L"PURBRIGHT   Radio & Television", 0xFF1E3A5C, 0xFFF0DFA8); }, 2),
        .30f + .55f * v.lamps);
    g.look = {.12f, .25f, {.10f * glow, .095f * glow, .085f * glow}};
    g.put(model::SHOP_BACK);
    g.light({-330, 700, 170}, 900, 1.3f * glow, 1.12f * glow, .85f * glow, 90);
    g.light({330, 700, 170}, 900, 1.3f * glow, 1.12f * glow, .85f * glow, 90);
    int* const pic = st.shop_tv;
    static std::vector<uint32_t> px(size_t(teletext::kWide) * teletext::kHigh);
    double& painted = st.shop_at;
    int& turn = st.shop_turn;
    teletext::Set* const other = st.other;
    if (s.set[1] && s.x) {
        for (int i = 0; i < 3; ++i)
            if (pic[i] < 0) pic[i] = machgl::picture(teletext::kWide, teletext::kHigh, nullptr, false);
        if (st.last - painted > .04 || painted > st.last) {
            const double dt = (std::max)(0., (std::min)(.2, st.last - painted));
            painted = st.last;
            turn = (turn + 1) % 4;
            for (int k = 0; k < 2; ++k) { other[k].channel = k ? 4 : 2; other[k].tick(*s.x, dt); }
            const teletext::Set& q = turn % 2 == 0 ? *s.set[1] : other[turn / 2];
            q.paint(*s.x, px.data());
            machgl::repaint(pic[turn % 2 == 0 ? 0 : 1 + turn / 2], px.data());
        }
    }
    const struct {
        float x, y;
        int p;
    } at[] = {{0, 446, 0}, {-270, 446, 1}, {270, 446, 2}, {-560, 226, 2}, {-290, 226, 2}, {0, 226, 1}, {290, 226, 1},
        {560, 226, 2}};
    int n = 0;
    for (const auto& q : at) {
        const Mat m = move({q.x, q.y, 96}) * ry(n > 2 && std::fabs(q.x) > 400 ? (q.x > 0 ? -.12f : .12f) : 0);
        g.put(model::BIG_TV, m);
        g.put(model::BIG_SCREEN, m * move({0, 118, 99}), pic[q.p], 1.f);
        ++n;
    }
    if (s.where != AT_SHOP) g.light({0, 560, 330}, 900, .16f, .20f, .30f, -120);
    g.put(model::SHOP_GLASS);
    g.look = {.8f, .8f, {.02f * glow, .02f * glow, .02f * glow}};
    const Mat pad = move({186, 556, 229});
    g.put(model::SHOP_PAD, pad,
        picture(
            "pad", 1, 504, 672,
            [](paint::Canvas& q) {
                q.text(L"TRY IT", L"Arial", 40, 0xFFA82A20, 0, 14, 504, paint::Canvas::CENTRE, true);
                q.text(L"press here, through the glass", L"Arial", 21, 0xFF16181A, 0, 58, 504, paint::Canvas::CENTRE);
                for (int i = 0; i < 12; ++i) {
                    const float x = 48 + 140.f * float(i % 3), y = 96 + 96.f * float(i / 3);
                    q.box(x, y, 124, 82, 0xFFF7F5EC, 10);
                    q.frame(x, y, 124, 82, 0xFF6A6E70, 2.5f, 10);
                    static const wchar_t* const n[12] = {
                        L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"TEXT", L"0", L"HOLD"};
                    const bool w = i == 9 || i == 11;
                    q.text(n[i], L"Arial", w ? 30.f : 52.f, 0xFF16181A, x, y + (w ? 24.f : 9.f), 124,
                        paint::Canvas::CENTRE, true);
                }
                static const uint32_t k[4] = {0xFFC8281E, 0xFF2E8A3A, 0xFFE0B81E, 0xFF2A5AB0};
                for (int i = 0; i < 4; ++i) q.box(48 + 105.f * float(i), 492, 90, 40, k[i], 8);
                q.box(48, 550, 124, 56, 0xFFF7F5EC, 8);
                q.text(L"REVEAL", L"Arial", 25, 0xFF16181A, 48, 562, 124, paint::Canvas::CENTRE, true);
                q.box(188, 550, 124, 56, 0xFFF7F5EC, 8);
                q.text(L"SIZE", L"Arial", 25, 0xFF16181A, 188, 562, 124, paint::Canvas::CENTRE, true);
                q.box(328, 550, 124, 56, 0xFFF7F5EC, 8);
                q.text(L"MIX", L"Arial", 25, 0xFF16181A, 328, 562, 124, paint::Canvas::CENTRE, true);
                q.text(L"MERETEXT  page 100 is the front page", L"Arial", 21, 0xFF1E3A5C, 0, 626, 504,
                    paint::Canvas::CENTRE, true);
            },
            2));
    Part& ground = g.put(st.mesh[model::BOX_SHADE], move({0, 1.4f, 160}) * scale(980, 1, 300));
    ground.tint[3] = .45f;
}
}

Mat remote_held() { return move({-112, 446, -330}) * ry(.12f) * rx(.90f) * scale(1.15f); }
Mat frame(const Place& p) {
    Mat m;
    const float c = std::cos(p.yaw), s = std::sin(p.yaw);
    m.m[0][0] = c; m.m[0][2] = s; m.m[2][0] = s; m.m[2][2] = -c;
    return m;
}
bool open(city::Loader gl, const wchar_t* game_dir, std::string& why) {
    close();
    if (!machgl::open(gl, why)) return false;
    st.dir = game_dir;
    for (int i = 0; i < model::kModels; ++i) st.mesh[i] = machgl::add(model::make(model::Id(i)));
    st.ok = true;
    // While the level's picture is still dark: reading them at the first box would hold up a frame.
    hands(true);
    hands(false);
    return true;
}
bool ready() { return st.ok; }
void close() { machgl::close(); st = State(); }
double milliseconds() { return machgl::milliseconds(); }

void draw(const city::View& v, const Show& s, double seconds) {
    if (!st.ok) return;
    const float dt = float((std::max)(0., (std::min)(.1, seconds - st.last)));
    st.last = seconds;
    st.budget = s.where == STREET ? 1 : 6;
    st.part.clear();
    st.light.clear();
    pick(s, v, dt);
    // Her own place first: its lamps count before those across the street.
    if (s.where == IN_ROOM) room(s, v, dt);
    if (s.where == AT_SHOP && s.shop_there) shop(s, v);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < s.boxes; ++i)
            if ((i == s.use) == (pass == 0))
                box(s, s.box[i], i == s.use && (s.where == IN_BOX || s.where == AT_BOOK), v, dt);
    if (s.where != AT_SHOP && s.where != IN_ROOM && s.shop_there) shop(s, v);
    if (s.room_there && s.where != IN_ROOM) {
        Stage g = stage(s.door);
        // The house has its own door; beside it hang a number and four bells.
        const Mat out = move({40, 60, 2});
        g.put(model::FRONT_DOOR, out);
        for (int i = 0; i < 4; ++i)
            g.put(model::BELL_LABEL, out * move({254, 586 - 29.f * float(i), 6.f}) * scale(16, 10, 1),
                picture("bell" + std::to_string(i), 1, 168, 108, [i](paint::Canvas& q) {
                    static const wchar_t* const n[] = {L"PELL", L"Croft", L"-", L"Not in"};
                    q.box(0, 0, 168, 108, 0xFFF4EED8);
                    q.text(n[i], i ? L"Segoe Print" : L"Arial", i ? 50.f : 48.f, 0xFF1C2F6A, 0, i ? 6.f : 24.f, 168,
                        paint::Canvas::CENTRE, !i);
                }));
        g.put(model::BELL_LABEL, out * move({246, 672, 7.4f}) * scale(76, 50, 1),
            picture("door31", 1, 256, 168, [](paint::Canvas& q) {
                q.box(0, 0, 256, 168, 0xFF1C2F4A);
                q.frame(6, 6, 244, 156, 0xFFF0EAD8, 6);
                q.text(L"31", L"Georgia", 118, 0xFFF4EED8, 0, 8, 256, paint::Canvas::CENTRE, true);
            }));
    }
    for (int i = 0; i < s.plates; ++i) {
        Stage g = stage(s.plate[i].at);
        const int k = s.plate[i].street;
        if (k < 0 || k >= city::kStreets) continue;
        g.put(model::POST);
        g.put(model::NAME_PLATE, move({0, 262, 0}),
            picture("street" + std::to_string(k), 1, 640, 108,
                [k](paint::Canvas& q) { paint::plate(q, city::kStreet[k].name); }));
    }
    // ---- her hand
    if (s.where != STREET) {
        const Place* p = s.where == IN_ROOM   ? &s.room
                         : s.where == AT_SHOP ? &s.shop
                         : s.use >= 0         ? &s.box[s.use].at
                                              : nullptr;
        if (p) {
            Stage g = stage(*p);
            if (s.where == IN_ROOM) {
                const float day = (1 - v.night), lamp = .25f + .75f * v.lamps;
                g.look.sun = g.look.sky = 0;
                g.look.air[0] = .23f * day + .085f * lamp;
                g.look.air[1] = .24f * day + .070f * lamp;
                g.look.air[2] = .25f * day + .055f * lamp;
            } else {
                const float noon = 1 - v.night;
                g.look = {.5f, .75f, {.02f + .10f * noon, .02f + .105f * noon, .018f + .11f * noon}};
            }
            // It keeps a little off the thing until it presses.
            const V3 out = s.where == IN_ROOM ? V3{4, 9, 7} : V3{4, -2, 11};
            draw_hand(g, s, seen(v, g), st.tip.v + out * (1 - st.press.v), s.hand.pose, s.hand.holds, st.hand_in.v,
                (st.tip.v.x > 60 ? .1f : 0));
        }
    }
    if (st.pager_up.v > .02f && s.x) {                                  // held up before her eyes, wherever she is
        Stage g;
        const float* r = v.rows;
        double o[3];
        city::lend(o);
        for (int k = 0; k < 3; ++k) {
            g.m.m[k][0] = r[k] * (k == 1 ? -1.f : 1.f);
            g.m.m[k][1] = r[4 + k] * (k == 1 ? -1.f : 1.f) * (v.proj[5] < 0 ? -1.f : 1.f);
            g.m.m[k][2] = r[8 + k] * (k == 1 ? -1.f : 1.f);
        }
        g.base[0] = r[3] - o[0]; g.base[1] = o[1] - r[7]; g.base[2] = r[11] - o[2];
        g.look = {.3f, .7f, {.03f, .03f, .028f}};
        const float e = st.pager_up.v;
        const Mat at = move({10, -12 - 60 * (1 - e), -72}) * rx(-.18f) * ry(-.12f) * scale(1.15f);
        g.light({30, 60, 10}, 400, .5f, .5f, .46f, 60);
        g.put(model::PAGER, at);
        const float scroll = s.pager_scroll;
        g.put(model::PAGER_FACE, at,
            picture(
                "pager",
                of(s.pager_line) + uint64_t(scroll) * 7919u + uint64_t(s.pager_number) * 31u +
                    uint64_t(s.x->now.stamp()) * 131u + 1,
                696, 264,
                [&](paint::Canvas& q) {
                    paint::pager(q, *s.x, s.pager_line, scroll, true, s.pager_number, s.pager_waiting);
                },
                0, false));
        for (int i = 0; i < 2; ++i) g.put(model::PAGER_KEY, at * move({-8 + 7.f * float(i), -5.8f, 4}));
        if (hands(s.gloves)) {                                        // lying on her fingers, the thumb by the keys
            const int b = s.gloves ? 1 : 0;
            const auto& h = st.hand[b][hand::REST];
            const Mat hm = at * move({8.5f, -11, -9}) * rz(1.02f) * ry(3.14159f) * rx(1.5708f) * move(h.grip * -1.f);
            g.put(st.skin[b][hand::REST], hm, st.hand_picture[0]);
            if (st.glove[b][hand::REST] >= 0) g.put(st.glove[b][hand::REST], hm, st.hand_picture[1]);
            machgl::change(st.arm, hand::arm(h, hm, {150, -160 - 60 * (1 - e), -10}, s.gloves));
            g.put(st.arm, Mat(), st.hand_picture[0]);
        }
    }
    machgl::draw(v, st.part, st.light);
}
void overlay(const Show& s, double seconds, int width, int height) {
    if (!st.ok) return;
    (void)seconds;
    std::vector<machgl::Sprite> list;              // her words, notes and keys: hud.h, from machines.cpp
    if (s.black > .004f) {
        if (st.dark < 0) {
            const uint32_t px[4] = {0xFF000000, 0xFF000000, 0xFF000000, 0xFF000000};
            st.dark = machgl::picture(2, 2, px, false);
        }
        list.insert(list.begin(), {st.dark, 0, 0, float(width), float(height), (std::min)(1.f, s.black)});
    }
    machgl::overlay(list, width, height);
}
} }
