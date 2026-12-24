// The Sovereign cinema: tickets, popcorn, and LAST TRAM TO MARSH END, a picture of 1936 in ten scenes that is drawn as it runs
// (laras_home/city/places_sovereign.py makes the room). Own story, own cards, nobody's film.
#include "city_rooms_play.h"
#include "machine_paint.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace play {
namespace {
constexpr float kPi = 3.14159265f;
constexpr int W = 480, H = 350;                     // what the scenes are drawn in
constexpr float kZoom = .75f;
constexpr int PW = 360, PH = 262;                   // what is really drawn: an old film is soft, and it costs time twelve times a second
constexpr float kWide = 10.0f, kTall = 7.3f;        // of the screen, SCREEN in places_sovereign.py
constexpr float kDeep = 32.62f;                     // no picture lies further from the door: a room's corners are millimetres in sixteen bits
constexpr float kLong = 96, kRate = 12;             // seconds, pictures a second
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float chance(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return float(n & 0xFFFFu) / 65536.f; }
uint32_t grey(float g, float a = 1) { const uint32_t v = uint32_t((std::min)(255.f, (std::max)(0.f, g * 255))); return uint32_t(a * 255) << 24 | v << 16 | v << 8 | v; }
void world(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] + z * c - x * s;
}
void add(std::vector<roomgl::Extra>& out, int room, const char* name, const float* at, float yaw = 0, float roll = 0) {
    roomgl::Extra e;
    e.room = room; e.model = model(name);
    if (e.model < 0) return;
    memcpy(e.p, at, sizeof e.p);
    const float b = yaw * .5f, a = roll * .5f;
    e.q[0] = std::sin(b) * std::sin(a); e.q[1] = std::sin(b) * std::cos(a); e.q[2] = std::cos(b) * std::sin(a); e.q[3] = std::cos(b) * std::cos(a);
    out.push_back(e);
}

// ==================================================================================================== the picture
using paint::Canvas;
void sky(Canvas& c, float top, float low, float to = H) { for (int i = 0; i < 24; ++i) c.box(0, to * i / 24, W, to / 24 + 1, grey(mix(top, low, (i + .5f) / 24))); }
void moon(Canvas& c, float x, float y, float r) { for (int i = 3; i > 0; --i) c.disc(x, y, r + i * 9.f, r + i * 9.f, grey(.9f, .07f)); c.disc(x, y, r, r, grey(.94f)); }

// Number 9: a car on four wheels, x and y where it stands, s its size. lit: how bright the windows are.
void tram(Canvas& c, float x, float y, float s, float shade, float lit, bool riders) {
    const auto q = [&](float a, float b, float w, float h, float g, float r = 0) { c.box(x + a * s, y + b * s, w * s, h * s, grey(g), r * s); };
    for (float w : {-52.f, -34.f, 34.f, 52.f}) c.disc(x + w * s, y - 5 * s, 6 * s, 6 * s, grey(shade * .3f));
    q(-78, -34, 156, 26, shade);
    q(-78, -36, 156, 3, shade * 1.7f);
    q(-74, -70, 148, 36, shade * .7f);
    q(-82, -78, 164, 9, shade * 1.4f, 4);
    for (int i = 0; i < 6; ++i) q(-69 + i * 23.4f, -66, 20, 27, lit);
    if (riders) {                                   // two of them, dark against the light
        c.disc(x + 11 * s, y - 55 * s, 4.6f * s, 5.4f * s, grey(.10f)); c.box(x + 4 * s, y - 50 * s, 14 * s, 11 * s, grey(.10f), 3 * s); c.box(x + 3 * s, y - 60 * s, 16 * s, 2.4f * s, grey(.10f));
        c.disc(x - 38 * s, y - 57 * s, 4.4f * s, 5 * s, grey(.10f)); c.box(x - 45 * s, y - 52 * s, 13 * s, 13 * s, grey(.10f), 3 * s); c.box(x - 43 * s, y - 64 * s, 10 * s, 4 * s, grey(.10f));
    }
    c.line(x - 6 * s, y - 78 * s, x + 30 * s, y - 112 * s, grey(shade * .8f), 2 * s);
    c.disc(x + 84 * s, y - 24 * s, 4 * s, 4 * s, grey(.98f));
    c.shape({x + 84 * s, y - 27 * s, x + 220 * s, y - 40 * s, x + 220 * s, y + 6 * s, x + 84 * s, y - 21 * s}, grey(1, .10f));
}
void title(Canvas& c, const wchar_t* a, float px, const wchar_t* b = nullptr) {     // a card with a border, as silent pictures had
    c.box(0, 0, W, H, grey(.05f));
    c.frame(22, 22, W - 44, H - 44, grey(.75f), 2); c.frame(29, 29, W - 58, H - 58, grey(.5f), 1);
    for (float x : {22.f, W - 22.f}) for (float y : {22.f, H - 22.f}) c.disc(x, y, 7, 7, grey(.75f));
    c.text(a, L"Georgia", px, grey(.92f), 50, b ? 104.f : 126.f, W - 100, Canvas::CENTRE, true, false, true);
    if (b) c.text(b, L"Georgia", px * .72f, grey(.80f), 60, 214, W - 120, Canvas::CENTRE, false, true, true);
}
void leader(Canvas& c, float t) {
    c.box(0, 0, W, H, grey(.62f));
    const float k = std::fmod(t, 1.25f) / 1.25f;
    std::vector<float> xy{W * .5f, H * .5f};
    for (int i = 0; i <= 24; ++i) { const float a = 2 * kPi * k * i / 24; xy.push_back(W * .5f + 420 * std::sin(a)); xy.push_back(H * .5f - 420 * std::cos(a)); }
    c.shape(xy, grey(.42f));
    c.line(0, H * .5f, W, H * .5f, grey(.15f), 2); c.line(W * .5f, 0, W * .5f, H, grey(.15f), 2);
    c.ring(W * .5f, H * .5f, 118, grey(.12f), 4); c.ring(W * .5f, H * .5f, 132, grey(.12f), 4);
    const wchar_t n[2] = {wchar_t(L'4' - (std::min)(3, int(t / 1.25f))), 0};
    c.text(n, L"Georgia", 150, grey(.08f), 0, H * .5f - 96, W, Canvas::CENTRE, true);
}
void street(Canvas& c, float t) {                   // rain, gas light, the houses go by; then it comes
    sky(c, .06f, .20f, 230);
    const float go = t * 26;
    for (int layer = 0; layer < 2; ++layer) {
        const float speed = layer ? 1.f : .45f, g = layer ? .13f : .09f;
        for (int i = -1; i < 9; ++i) {
            const int n = i + int(go * speed / 74);
            const float x = i * 74.f - std::fmod(go * speed, 74.f), h = 96 + 74 * chance(uint32_t(n * 7 + layer * 91));
            c.box(x, 230 - h, 72, h, grey(g));
            c.shape({x - 2, 230 - h, x + 36, 230 - h - 26, x + 74, 230 - h}, grey(g * .8f));
            for (int j = 0; j < 3; ++j) for (int k = 0; k < 2; ++k)
                if (chance(uint32_t(n * 31 + j * 5 + k * 3 + layer)) > .62f) c.box(x + 12 + k * 30, 244 - h + j * 32, 15, 20, grey(layer ? .74f : .40f));
        }
    }
    c.box(0, 230, W, H - 230, grey(.10f));
    for (int i = 0; i < 9; ++i) c.box(0, 236 + i * 13.f, W, 2, grey(.20f - .012f * i));
    c.line(0, 268, W, 268, grey(.52f), 2); c.line(0, 276, W, 276, grey(.52f), 2);
    for (int i = -1; i < 4; ++i) {                  // lamps, and what they do to a wet road
        const float x = i * 190.f + 90 - std::fmod(go * 1.4f, 190.f);
        c.line(x, 284, x, 128, grey(.05f), 4); c.disc(x, 122, 9, 11, grey(.97f)); c.disc(x, 122, 30, 32, grey(1, .16f)); c.disc(x, 122, 60, 64, grey(1, .07f));
        c.disc(x, 306, 34, 7, grey(1, .20f));
    }
    if (t > 4) tram(c, mix(-190, 250, ease((t - 4) / 8)), 272, 1.25f, .30f, .92f, true);
    for (int i = 0; i < 70; ++i) {
        const float x = W * chance(uint32_t(i * 13 + int(t * kRate) * 7)), y = H * chance(uint32_t(i * 29 + int(t * kRate) * 3));
        c.line(x, y, x - 5, y + 22, grey(.85f, .22f), 1);
    }
}
void face(Canvas& c, float x, float y, float s, bool cap, bool blink) {         // seen from the side of the light: a head, a hat, a coat
    c.shape({x - 56 * s, H + 4.f, x - 44 * s, y + 52 * s, x - 14 * s, y + 38 * s, x + 14 * s, y + 38 * s, x + 44 * s, y + 52 * s, x + 56 * s, H + 4.f}, grey(cap ? .16f : .30f));
    c.box(x - 9 * s, y + 18 * s, 18 * s, 26 * s, grey(.62f));
    c.disc(x, y, 23 * s, 29 * s, grey(.80f));
    c.disc(x + (cap ? 5 : -5) * s, y + 3 * s, 17 * s, 24 * s, grey(.88f));
    const float to = cap ? -5.f : 4.f;              // they look at each other
    for (float e : {-9.f, 8.f}) {
        c.disc(x + (e + to) * s, y - 1 * s, 3.4f * s, blink ? .7f * s : 2.6f * s, grey(.12f));
        c.line(x + (e + to - 5) * s, y - 8 * s, x + (e + to + 5) * s, y - (cap ? 8.f : 9.5f) * s, grey(.22f), 1.6f * s);
    }
    c.lines({x + to * 1.3f * s, y + 1 * s, x + to * 2.1f * s, y + 9 * s, x + to * 1.1f * s, y + 10 * s}, grey(.45f), 1.6f * s);
    if (cap) c.shape({x + (to - 10) * s, y + 15 * s, x + to * s, y + 11 * s, x + (to + 10) * s, y + 15 * s, x + to * s, y + 14 * s}, grey(.20f));      // a moustache
    else { c.disc(x + to * s, y + 17 * s, 5 * s, 2.4f * s, grey(.18f)); c.disc(x + (to + 13) * s, y + 9 * s, 4 * s, 3 * s, grey(.70f)); }
    if (cap) { c.box(x - 27 * s, y - 32 * s, 54 * s, 17 * s, grey(.10f), 5 * s); c.box(x - 4 * s, y - 18 * s, 36 * s, 5 * s, grey(.05f), 2 * s); c.disc(x, y - 24 * s, 4 * s, 4 * s, grey(.80f)); }
    else { c.disc(x, y - 17 * s, 47 * s, 9 * s, grey(.12f)); c.box(x - 22 * s, y - 42 * s, 44 * s, 26 * s, grey(.12f), 9 * s); c.box(x - 23 * s, y - 24 * s, 46 * s, 6 * s, grey(.56f)); }
}
void inside(Canvas& c, float t) {                   // two people, a strap, lamps going by outside
    c.box(0, 0, W, H, grey(.26f));
    const float sway = 3 * std::sin(t * 2.1f);
    for (int i = 0; i < 3; ++i) {
        const float x = 26 + i * 152.f;
        c.box(x, 52, 128, 138, grey(.05f));
        for (int j = 0; j < 2; ++j) { const float a = std::fmod(j * 300.f + 900 - t * 170, 600.f) - 60; if (a > x - 8 && a < x + 136) { const float b = (std::min)((std::max)(a, x + 5), x + 123); c.disc(b, 104, 5, 6, grey(1)); c.disc(b, 104, 5, 26, grey(1, .22f)); } }
        c.frame(x, 52, 128, 138, grey(.46f), 5);
    }
    c.box(0, 26, W, 7, grey(.50f)); c.box(0, 214, W, 6, grey(.40f));
    for (int i = 0; i < 4; ++i) { const float x = 60 + i * 120.f; c.line(x, 32, x + sway * 1.6f, 66, grey(.62f), 3); c.ring(x + sway * 1.6f, 76, 10, grey(.66f), 4); }
    const float bow = ease((t - 4) / 1.2f) * (1 - ease((t - 9) / 1.2f));
    face(c, 150 + sway, 158, 1.35f, false, std::fmod(t + 1.1f, 3.7f) < .16f);
    face(c, 338 + sway * .7f - 20 * bow, 138 + 10 * bow, 1.45f, true, std::fmod(t, 4.3f) < .16f);
    c.box(214 + sway * .5f, 262, 92, 58, grey(.17f), 5); c.box(214 + sway * .5f, 282, 92, 4, grey(.42f));       // her suitcase between them
    if (bow > .3f) c.box(286 - 20 * bow, 232, 16, 24, grey(.95f));                                          // a ticket
}
void coast(Canvas& c, float t) {                    // out of the town, along the sea
    sky(c, .05f, .30f, 210);
    moon(c, 356, 74, 27);
    c.box(0, 210, W, H - 210, grey(.13f));
    for (int i = 0; i < 26; ++i) { const float y = 214 + i * 3.4f, w = 14 + i * 2.6f + 10 * std::sin(t * 2 + i * 1.7f); c.box(356 - w * .5f + 6 * std::sin(i * 2.1f + t), y, w, 1.6f, grey(.88f, .75f)); }
    c.box(66, 150, 12, 62, grey(.24f)); c.disc(72, 146, 6, 6, grey(1));             // the light
    const float a = t * 1.1f;
    c.shape({72, 146, 72 + 460 * std::cos(a), 146 + 120 * std::sin(a) - 26, 72 + 460 * std::cos(a), 146 + 120 * std::sin(a) + 26}, grey(1, .12f));
    c.shape({0, 304, W, 288, W, float(H), 0, float(H)}, grey(.06f));
    c.line(0, 301, W, 285, grey(.55f), 2);
    tram(c, mix(-90, 420, t / 14), mix(301, 289, t / 14), .62f, .20f, .95f, true);
}
void sail(Canvas& c, float t) {                     // the rails end. It does not
    sky(c, .05f, .34f, 196);
    moon(c, 240, 66, 34);
    c.box(0, 196, W, H - 196, grey(.15f));
    for (int i = 0; i < 40; ++i) { const float y = 199 + i * 3.6f, w = 16 + i * 3.4f + 12 * std::sin(t * 2.3f + i * 1.9f); c.box(240 - w * .5f + 8 * std::sin(i * 1.7f + t), y, w, 1.8f, grey(.92f, .72f)); }
    c.box(0, 262, mix(170, 60, t / 12), 9, grey(.05f));                                                     // the pier, falling behind
    for (int i = 0; i < 4; ++i) c.box(12 + i * 44.f - t * 4, 270, 6, 40, grey(.05f));
    const float x = mix(60, 300, ease(t / 11)), y = 262 + 12 * ease((t - 3) / 2) + 3 * std::sin(t * 1.9f) * ease((t - 3) / 2);
    tram(c, x, y, mix(.95f, .60f, t / 12), .24f, .96f, true);
    if (t > 3.4f) for (int i = 0; i < 4; ++i) { const float w = 30 + i * 26 + 30 * std::fmod(t, 1.f); c.oval(x, y + 2, w, w * .12f, grey(.9f, .38f - .08f * i), 1.5f); }
}
void morning(Canvas& c, float t) {
    sky(c, .42f, .90f, 218);
    c.disc(300, 218 - 30 * ease(t / 9), 42, 42, grey(1));
    c.box(0, 218, W, H - 218, grey(.46f));
    for (int i = 0; i < 30; ++i) { const float y = 221 + i * 4.3f, w = 40 + i * 6.f + 14 * std::sin(t * 1.7f + i * 2.3f); c.box(300 - w * .5f, y, w, 2, grey(.98f, .7f)); }
    tram(c, 212 - 14 * t / 10, 221, .13f, .12f, .55f, false);
    for (int i = 0; i < 5; ++i) {                   // gulls
        const float x = 90 + i * 66.f + 12 * t, y = 84 + 26 * std::sin(i * 2.2f) + 5 * std::sin(t * 1.4f + i), f = 5 + 4 * std::sin(t * 7 + i * 1.3f);
        c.lines({x - 11, y - f, x - 4, y, x, y + 2, x + 4, y, x + 11, y - f}, grey(.12f), 2);
    }
}
void film(Canvas& c, float t) {
    if (t < 5) leader(c, t);
    else if (t < 12) title(c, L"LAST TRAM TO MARSH END", 37, L"A Sovereign Picture");
    else if (t < 26) street(c, t - 12);
    else if (t < 31) title(c, L"It leaves at eight minutes to twelve. Nobody has ever asked where it sleeps.", 25);
    else if (t < 45) inside(c, t - 31);
    else if (t < 50) title(c, L"\u201cWhere to, miss?\u201d", 32, L"\u201cAs far as it goes.\u201d");
    else if (t < 64) coast(c, t - 50);
    else if (t < 76) sail(c, t - 64);
    else if (t < 81) title(c, L"\u201cThat will be fourpence.\u201d", 32);
    else if (t < 91) morning(c, t - 81);
    else title(c, L"THE END", 46, L"Mind the step.");
}
// Between the shows: the lights are up, a slide is on.
void slide(Canvas& c, int which) {
    for (int i = 0; i < 32; ++i) { const float f = .5f + .5f * std::sin(i * 1.9f); c.box(i * 15.f, 0, 16, H, 0xFF000000u | uint32_t(90 + 70 * f) << 16 | uint32_t(14 + 14 * f) << 8 | uint32_t(24 + 16 * f)); }
    static const wchar_t* const big[] = {L"ICES", L"HOBDAY'S\nThe Copper Kettle", L"LOST A GLOVE?", L"NEXT WEEK\nFog over Port Row"};
    static const wchar_t* const small_[] = {L"are being brought to you. Sit still.", L"Kingsway, by the crossing. Tea since 1926.", L"Ask at the police station. They have eleven.", L"He knew too little."};
    c.box(70, 84, W - 140, 182, 0xFFF2E6C8u, 12); c.frame(78, 92, W - 156, 166, 0xFF962224u, 3, 8);
    c.text(big[which & 3], L"Georgia", 32, 0xFF962224u, 84, which & 1 ? 106.f : 120.f, W - 168, Canvas::CENTRE, true, false, true);
    c.text(small_[which & 3], L"Georgia", 17, 0xFF2A2020u, 92, 200, W - 184, Canvas::CENTRE, false, true, true);
}
void wear(std::vector<uint32_t>& px, uint32_t n) {  // sixty years in a tin: grain, a scratch, a corner darker than it should be
    uint32_t s = n * 2654435761u + 17u;
    const float beat = .93f + .07f * chance(n * 3u), scratch = chance(n / 7u) > .45f ? PW * chance(n / 7u * 5u) : -9.f;
    const int jump = chance(n * 11u) > .93f ? 2 : 0;
    for (int y = 0; y < PH; ++y) for (int x = 0; x < PW; ++x) {
        uint32_t& p = px[size_t(y) * PW + size_t(x)];
        s = s * 1664525u + 1013904223u;
        const float u = float(x) / PW * 2 - 1, v = float(y) / PH * 2 - 1;
        float g = float(p & 255u) * beat * (1 - .30f * (u * u * u * u + v * v * v * v) * .8f) + float(int(s >> 26) - 32) * .42f;
        if (std::fabs(float(x) - scratch) < .8f) g += 42;
        if (y < jump) g = 6;
        g = (std::min)(255.f, (std::max)(0.f, g));
        p = 0xFF000000u | uint32_t(g * .90f) << 16 | uint32_t(g * .97f) << 8 | uint32_t(g);      // r in the low byte: a little warm
    }
}

// ==================================================================================================== what is hers, what runs
struct { bool ticket = false; float shown = 99; int corn = 0; bool carried = false; } hers;
bool showing(float h) { return (h >= 14.25f && h < 16) || (h >= 17.5f && h < 19.25f) || (h >= 20.25f && h < 22.5f); }
float reel(float h) {                               // where the film is when she comes in: it began when the clock said so, then again and again
    const float from = h >= 20.25f ? 20.25f : h >= 17.5f ? 17.5f : 14.25f;
    return std::fmod((h - from) * 3600, kLong);
}

void dress(int room, float hour, int, float, std::vector<roomgl::Extra>& out) {
    const Mark clock = mark_of("sovereign", "sv_clock"), slot = mark_of("sovereign", "sv_ticket");
    if (clock.there) {
        const float h = std::fmod(hour, 12.f), min = (h - std::floor(h)) * 60;
        add(out, room, "sv_hand_h", clock.p, clock.yaw, -h / 12 * 2 * kPi);
        add(out, room, "sv_hand_m", clock.p, clock.yaw, -min / 60 * 2 * kPi);
    }
    if (slot.there && hers.shown < 5) { float c[3]; world(slot, 0, -.05f + .05f * ease(hers.shown / .5f), 0, c); add(out, room, "sv_ticket", c, slot.yaw); }
}
const Dressed kDress("sovereign", dress);

class Told final : public Thing {
    std::vector<std::string> lines_;
    const char* sound_;
    float p_[3];
    size_t k_ = 0;
public:
    Told(std::vector<std::string> l, const char* sound, const float* p) : lines_(std::move(l)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { p.say(lines_[(k_++ + size_t(p.day)) % lines_.size()]); if (sound_) p.sound(sound_, p_, .6f); }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
};
class See final : public Thing {                    // her eyes go there until a key says otherwise
    const char *key_, *mark_;
    float t_ = 0;
    bool on_ = false;
    Mark m_;
public:
    See(const char* key, const char* mark) : key_(key), mark_(mark) {}
    void begin(Play& p) override { m_ = p.mark(mark_); on_ = m_.there; t_ = 0; p.say(key_); }
    bool step(Play&, bool pressed, uint32_t, uint32_t fresh, float dt) override { t_ += dt; if (t_ > .5f && (pressed || (fresh & 15u))) on_ = false; return on_; }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override {
        if (!on_) return false;
        const float k = ease(t_ / 1.4f);
        world(m_, .10f * (1 - k), -.06f, mix(2.1f, 1.55f, k), from); world(m_, 0, 0, 0, look);
        return true;
    }
};
class Ticket final : public Thing {
    float p_[3];
public:
    explicit Ticket(const float* p) { memcpy(p_, p, 12); hers = {}; }
    void begin(Play& p) override {
        if (hers.ticket) { p.say("sv_ticket_again"); return; }
        hers.ticket = true; hers.shown = 0;
        p.sound("cs_ticket", p_, .8f);
        p.say(showing(p.hour) ? "sv_ticket_late" : "sv_ticket");
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play&, float dt) override { hers.shown = (std::min)(99.f, hers.shown + dt); }
};
class Corn final : public Thing {
    Mark m_;
public:
    void begin(Play& p) override {
        m_ = p.mark("sv_bag");
        if (hers.corn > 0) { p.say("sv_corn_again"); return; }
        hers.corn = 8; hers.carried = false;
        p.sound("chips_scoop", m_.p, .8f); p.sound("paper_bag", m_.p, .6f);
        static const char* const k[] = {"sv_corn_1", "sv_corn_2"};
        p.say(k[p.day & 1]);
    }
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float) override { if (hers.corn > 0 && !hers.carried && m_.there && std::hypot(p.lara[0] - m_.p[0], p.lara[2] - m_.p[2]) > 1.9f) hers.carried = true; }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override { if (hers.corn > 0 && !hers.carried && m_.there) add(e, p.at, "sv_bag", m_.p); }
};

// ------------------------------------------------------------------------------------------ the seat in the middle of the seventh row
class Seat final : public Thing {
    Mark m_, screen_, box_;
    float t_ = 0, hand_ = -1, whirr_ = 0;
    bool on_ = false;
    int card_ = -1, lines_ = 0;
    uint64_t of_ = 0;
    float reel_ = -1;                               // seconds into the film, or into the slides: hers, for the town's clock runs twenty times as fast
    bool runs_ = false;
    std::vector<uint32_t> px_;
    void find(Play& p) { if (!m_.there) { m_ = p.mark("sv_mine"); screen_ = p.mark("sv_screen"); box_ = p.mark("sv_box");
        screen_.p[2] = (std::max)(screen_.p[2], -kDeep); } }
    void roll(const Play& p, float dt) {
        if (const bool now = showing(p.hour); reel_ < 0 || now != runs_) { runs_ = now; reel_ = now ? reel(p.hour) : 0; }
        else reel_ = std::fmod(reel_ + dt, runs_ ? kLong : 48.f);
    }
public:
    void begin(Play& p) override {
        find(p);
        on_ = m_.there; t_ = 0; hand_ = -1; card_ = -1;
        p.sound("room_chair", m_.p, .5f);
        if (hers.corn > 0) hers.carried = true;
        p.say(!hers.ticket ? "sv_noticket" : showing(p.hour) ? "sv_sit" : "sv_wait");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        roll(p, dt);
        if (!on_) return false;
        t_ += dt;
        if (hand_ >= 0 && (hand_ += dt) > 1.6f) hand_ = -1;
        if (pressed && t_ > .5f && hand_ < 0) {
            if (hers.corn > 0) { --hers.corn; hand_ = 0; p.sound("chip_crunch", m_.p, .7f); if (hers.corn == 4) p.say("sv_crunch"); else if (!hers.corn) p.say("sv_corn_end"); }
            else { static const char* const k[] = {"sv_row_1", "sv_row_2", "sv_row_3"}; p.say(k[(lines_++ + p.day) % 3]); hand_ = 0; }
        }
        if (t_ > 4 && runs_) {            // the cards of the film, for who does not read them in English
            static const struct { float at; const char* key; } cards[] = {{26, "sv_card_1"}, {45, "sv_card_2"}, {76, "sv_card_3"}, {91, "sv_card_4"}};
            for (int i = 0; i < 4; ++i) if (card_ != i && reel_ >= cards[i].at && reel_ < cards[i].at + 2) { card_ = i; p.say(cards[i].key); }
        }
        return true;
    }
    void idle(Play& p, float dt) override {
        find(p);
        roll(p, dt);
        on_ = false; hand_ = -1;
        if (box_.there && showing(p.hour) && p.lara[2] < -11 && (whirr_ += dt) > 1.4f) { whirr_ = 0; p.sound("vv_whirr", box_.p, .12f); }
    }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!on_ || !screen_.there) return false;
        const float s = .008f * std::sin(t_ * .5f), k = ease(t_ / 1.5f);
        world(m_, 0, 1.17f + s, -.02f, from);
        world(screen_, 0, mix(1.6f, kTall * .47f, k), 0, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>& s) override {
        find(p);
        if (on_ && hers.corn > 0) { float c[3]; const float k = hand_ >= 0 ? std::sin(kPi * hand_ / 1.6f) : 0.f; world(m_, .16f, .62f + .05f * k, .44f, c); add(e, p.at, "sv_bag", c, m_.yaw + .4f); }
        if (!screen_.there || p.lara[2] > -9.5f) return;                                       // from the foyer nobody sees it
        if (reel_ < 0) roll(p, 0);
        const bool runs = runs_;
        const uint64_t of = runs ? 1000 + uint64_t(reel_ * kRate) : 1 + uint64_t(reel_ / 12);
        if (of != of_ || px_.empty()) {
            of_ = of;
            Canvas c(PW, PH, 0xFF000000u);
            c.zoom(kZoom);
            if (runs) film(c, float(of - 1000) / kRate); else slide(c, int(of - 1));
            px_ = c.rgba();
            if (runs) wear(px_, uint32_t(of));
        }
        const int id = canvas("sv_film", PW, PH, px_, of);     // every time: picture() knows only what lies in the file
        if (id < 0) return;
        roomgl::Screen q;
        q.room = p.at; q.picture = id;
        world(screen_, -kWide * .5f, 0, 0, q.o);
        q.u[0] = kWide * std::cos(screen_.yaw); q.u[1] = 0; q.u[2] = -kWide * std::sin(screen_.yaw);
        q.v[0] = 0; q.v[1] = kTall; q.v[2] = 0;
        q.glow = runs ? 1.f : .55f; q.rough = .9f;
        s.push_back(q);
    }
};

std::unique_ptr<Thing> make_sv(const std::string& what, const float* p) {
    using L = std::vector<std::string>;
    const auto is = [&](const char* s) { return what == s; };
    if (is("sv_sit")) return std::make_unique<Seat>();
    if (is("h_sv_ticket")) return std::make_unique<Ticket>(p);
    if (is("h_sv_pop")) return std::make_unique<Corn>();
    if (is("sv_poster")) return std::make_unique<See>("sv_poster_1", "sv_poster");
    if (is("sv_times")) return std::make_unique<See>("sv_times_1", "sv_times");
    if (is("sv_circle")) return std::make_unique<Told>(L{"sv_circle_1", "sv_circle_2"}, nullptr, p);
    if (is("sv_organ")) return std::make_unique<Told>(L{"sv_organ_1", "sv_organ_2"}, nullptr, p);
    return nullptr;
}
const Registered kSovereign("sv_", make_sv), kHand("h_sv_", make_sv);
}
} } }
