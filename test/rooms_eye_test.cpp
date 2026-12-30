// The camera of the rooms (city_rooms_eye.h) on her way in, out of a corner and along a wall; and that she is drawn again whatever ends
// the moments in which something in a room has her eyes (city_rooms_unseen.h).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include "../src/city_rooms_eye.h"
#include "../src/city_sight.h"
#include "../src/city_rooms_unseen.h"
using namespace trmod::city::roomeye;
static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
namespace sight = trmod::city::sight;
static bool in_wall(const Frame& f, const V& e) { return e.z > -.36f && e.z < .01f && std::fabs(e.x - f.door) > f.half - .05f; }
static bool in_air(const Frame& f, const V& e) {
    return e.z > 0 || (std::fabs(e.x) < f.w * .5f && e.z > -.35f - f.d && e.y < f.h && !in_wall(f, e) && !(f.cut[3] > 0 && e.x * f.cut[0] + e.z * f.cut[1] > f.cut[2] - .35f));
}
// As city::eye has it, in metres of the room. Returns how far the lens is from her; the view must not have turned.
static float lens(const Frame& f, const V& her, sight::V& e, sight::V& look, sight::State& s) {
    const auto units = [](const sight::V& v) { return v * sight::kM; };
    const sight::V d0 = (look - e) * (1 / sight::len(look - e)), t{her.x, her.y, her.z};
    sight::V a = units(e), b = units(look);
    const float r = sight::behind(units(t), a, b, s, 1 / 30.f, most(f, her, sight::len(e - t)) * sight::kM, [&](const sight::V& p, const sight::V& q) {
        const float k = 1 / sight::kM;
        return clear(f, {p.x * k, p.y * k, p.z * k}, {q.x * k, q.y * k, q.z * k});
    });
    const sight::V d1 = (b - a) * (1 / sight::len(b - a));
    CHECK(sight::len(d1 - d0) < .004f);
    e = a * (1 / sight::kM); look = b * (1 / sight::kM);
    return r / sight::kM;
}
// She walks from the pavement through the door, turning by yaw at the end; the game's camera hangs 2.9 m behind her. armed: it looks over her
// shoulder at a point well before her, which may lie in the wall.
static void walk(const Frame& f0, float lean, float bend, bool armed) {
    Frame f = f0;
    sight::State s;
    sight::V was;
    bool first = true;
    float x = f.door + std::sin(lean) * 1.2f, z = .9f, yaw = lean, cam = lean, near_ = 9, out_ = 0;
    for (int i = 0; i < 150; ++i) {
        if (z < -2.2f && bend != 0) yaw += (std::max)(-.09f, (std::min)(.09f, bend - yaw));
        cam += (yaw - cam) * .16f;
        if (i < 110) { x -= std::sin(yaw) * .055f; z -= std::cos(yaw) * .055f; }
        x = (std::min)(f.w * .5f - .3f, (std::max)(.3f - f.w * .5f, x));             // no farther than the wall
        if (f.cut[3] > 0 && x * f.cut[0] + z * f.cut[1] > f.cut[2] - .65f && z < -.4f) x = (f.cut[2] - .65f - z * f.cut[1]) / f.cut[0];
        f.open = z > -3.4f && i < 100;
        const V t{x, 1.22f, z};
        const float c = std::cos(cam), n = std::sin(cam);
        sight::V e{x + n * 2.9f, 1.95f, z + c * 2.9f}, look{x, 1.22f, z};
        if (armed) { e = {x + n * .92f + c * .5f, 1.4f, z + c * .92f - n * .5f}; look = e + sight::V{-n * 2.36f, -.2f, -c * 2.36f}; }
        if (z < -.15f) {
            const float off = lens(f, t, e, look, s);
            if (!in_air(f, {e.x, e.y, e.z})) printf("    step %d: she %.2f %.2f, the camera %.2f %.2f %.2f\n", i, x, z, e.x, e.y, e.z);
            CHECK(in_air(f, {e.x, e.y, e.z}));
            near_ = (std::min)(near_, off);
            if (!first) out_ = (std::max)(out_, std::hypot(e.x - x, e.z - z) - std::hypot(was.x, was.z));
            was = {e.x - x, 0, e.z - z};
            first = false;
        }
    }
    printf("  lean %5.2f bend %5.2f%s: never nearer than %.2f m, out again by %.2f m a step at the most\n", lean, bend, armed ? ", armed" : "", near_, out_);
    CHECK(out_ < .20f);
}
// ---- drawn or not
struct Her {                                        // the game round it: steps of 33 ms, a picture after every one of them or after several
    trmod::city::unseen::Unseen u;
    long long ms = 5000;
    int health = 1000, seen = 0, unseen_ = 0;       // pictures with her and without her since somebody last asked
    // away: a thing has her eyes; beside: it looks at her; eyes: the camera stands there. A step, her body, the camera, as the game has them.
    void step(bool away, bool beside = false, bool eyes = true, bool well = true, int gives = 0, int pictures = 1) {
        const int before = health;
        health -= gives;
        u.step(away && !beside, well, before, health, ms);
        if (pictures) { ++(u.now(ms) ? unseen_ : seen); u.camera(away && eyes); }
        ms += 33;
    }
    void run(int n, bool away, bool beside = false, bool eyes = true, bool well = true) { for (int i = 0; i < n; ++i) step(away, beside, eyes, well); }
    void ask() { seen = unseen_ = 0; }
    int until_seen(int most = 400) {                // pictures without her until the first with her: nobody but the caller goes on
        for (int i = 0; i < most; ++i, ms += 33) if (!u.now(ms)) return i;
        return most;
    }
};
static void unseen() {
    { Her h; h.run(300, false); CHECK(h.unseen_ == 0); }                                                  // she walks about
    { Her h; h.run(300, false, false, true); CHECK(h.unseen_ == 0); }                                     // whatever a camera says
    { Her h; h.run(9, false); h.ask(); h.run(900, true); CHECK(h.seen == 0 && h.unseen_ == 900);          // not in one picture, not in the first
      h.ask(); h.run(300, false); CHECK(h.unseen_ == 0); }                                                // and there at once when she gets up
    { Her h; h.run(300, true, true); CHECK(h.unseen_ == 0); }                                             // the booth photographs her
    { Her h; h.run(60, true); h.run(60, true, true); h.ask(); h.run(60, true); CHECK(h.seen == 0);        // a thing may change its mind
      h.ask(); h.run(60, true, true); CHECK(h.unseen_ == 0); }
    { Her h; h.run(60, true); h.ask(); h.run(200, true, false, false); CHECK(h.unseen_ <= 13 && h.seen >= 187); }          // the editor's camera, a machine's, a story's
    { Her h; h.run(60, true); h.ask(); h.run(200, true, false, true, false); CHECK(h.unseen_ == 0); }     // a scene; in the air; dead
    { Her h; h.run(60, true); h.ask(); h.health -= 30; h.run(89, true); CHECK(h.unseen_ == 0);            // a blow
      h.ask(); h.run(60, true); CHECK(h.seen <= 1); }
    { Her h; h.run(60, true); h.ask(); for (int i = 0; i < 90; ++i) h.step(true, false, true, true, i % 9 == 0 ? 5 : 0); CHECK(h.seen == 0); }        // blood, freely given
    { Her h; h.run(60, true); h.ask(); h.health += 300; h.run(60, true); CHECK(h.seen == 0); }            // and what mends her
    { Her h; h.run(60, true); CHECK(h.until_seen() <= 31); }                                              // another level: no step any more
    { Her h; h.run(60, true); h.u.clear(); CHECK(h.until_seen() == 0); h.run(60, false); CHECK(h.until_seen() == 0); }     // the city is closed
    { Her h; h.run(60, true); h.u.clear(); h.health = 400; h.ask(); h.run(60, true); CHECK(h.seen == 0); }                 // opened anew with less health: no blow
    for (int slow = 1; slow <= 10; ++slow) {                                                              // three pictures a second: no hips between two of them
        Her h; h.run(9, false); h.ask();
        for (int i = 0; i < 600; ++i) h.step(true, false, true, true, 0, i % slow == slow - 1);
        CHECK(h.seen == 0 && h.unseen_ == 600 / slow);
    }
    { Her h; h.run(60, true); h.ask(); h.ms += 900; h.run(60, true); CHECK(h.seen == 0); }                // the disk was busy for a moment
    { Her h; srand(7);                                                                                    // anything at all, in any order: when it is over she is there
      for (int k = 0; k < 4000; ++k) {
          const bool away = rand() % 3 != 0, beside = rand() % 6 == 0, eyes = rand() % 5 != 0, well = rand() % 9 != 0;
          for (int i = rand() % 40; i-- > 0;) { if (rand() % 50 == 0) h.health = 1 + rand() % 1000; h.step(away, beside, eyes, well, 0, rand() % 4 != 0); if (!away || beside || !well) CHECK(!h.u.now(h.ms)); }
          if (rand() % 40 == 0) h.u.clear();
          h.step(false); CHECK(!h.u.now(h.ms));
      } }
    // And everybody asks: what works out her joints, her shadow, and above all what draws her, which is a function of its own.
    const auto whole = [](const char* f) { std::ifstream in(std::string("src/") + f, std::ios::binary); std::stringstream s; s << in.rdbuf(); return s.str(); };
    const auto times = [](const std::string& t, const char* w) { int n = 0; for (size_t i = 0; (i = t.find(w, i)) != std::string::npos; ++i) ++n; return n; };
    CHECK(times(whole("facing.cpp"), "|| city::rooms_hides_her() || filmplay::without_her())) return;") == 1 && times(whole("city_game.cpp"), "&& !rooms_hides_her()") == 1);
    CHECK(times(whole("city_game.cpp"), "if (it == tr1::lara_item() && (bus_hides_her() || rooms_hides_her() || filmplay::without_her())) return;\n    g_show(it);") == 1);
    CHECK(times(whole("city_game.cpp"), "install_entry_hook(g_base + tr1::RVA_SHOW_LARA,") == 1 && times(whole("proxy.cpp"), "    city::her_install();") == 1);
    CHECK(times(whole("game_tr1.h"), "RVA_SHOW_LARA     = 0xFF60;") == 1);
    // The gate on the hill draws the city again from another corner: without the rooms.
    CHECK(times(whole("home_gate.cpp"), "city::among = nullptr;") == 1 && times(whole("home_gate.cpp"), "city::among = rooms;") == 1);
    const std::string rooms = whole("city_rooms.cpp");
    const size_t shut = rooms.find("void rooms_close() {");
    CHECK(shut != std::string::npos && rooms.find("unseen_.clear()", shut) < rooms.find("\n}\n", shut));
}
int main() {
    unseen();
    Frame kettle;
    kettle.w = 18.8f; kettle.d = 10.6f; kettle.h = 3.85f; kettle.door = 2.05f; kettle.half = .45f;
    kettle.cut[0] = .695f; kettle.cut[1] = .72f; kettle.cut[2] = 2.35f; kettle.cut[3] = 1;
    kettle.leaf[0] = 2.50f; kettle.leaf[1] = -.33f; kettle.leaf[2] = -.08f; kettle.leaf[3] = -.93f;
    Frame nells;
    nells.w = 6; nells.d = 9; nells.h = 2.9f; nells.door = 1.9f;
    for (const Frame& f : {kettle, nells}) {
        printf("room %.0f by %.0f\n", f.w, f.d);
        for (const float lean : {0.f, .3f, -.3f, .5f, -.5f}) for (const float bend : {0.f, 1.4f, -1.4f}) for (const bool armed : {false, true}) walk(f, lean, bend, armed);
    }
    // Standing anywhere, the mouse anywhere: never in a wall, and it looks where it looked (lens() has an eye on that).
    int many = 0, close = 0;
    for (const Frame& f0 : {kettle, nells}) for (int o = 0; o < 2; ++o) for (float x = -f0.w * .5f + .35f; x < f0.w * .5f - .3f; x += .31f) for (float z = -.65f; z > .35f - f0.d - .35f; z -= .37f) {
        Frame f = f0;
        f.open = o != 0;
        const V t{x, 1.22f, z};
        if (f.cut[3] > 0 && x * f.cut[0] + z * f.cut[1] > f.cut[2] - .7f) continue;
        for (int a = 0; a < 24; ++a) for (const float high : {-.9f, .73f, 2.2f}) {
            sight::State s;
            sight::V e{x + std::sin(a * .2618f) * 2.9f, 1.22f + high, z + std::cos(a * .2618f) * 2.9f}, look{x, 1.22f, z};
            const float off = lens(f, t, e, look, s);
            CHECK(in_air(f, {e.x, e.y, e.z}) && e.y > 0);
            ++many;
            close += off < .48f;
        }
    }
    printf("%d views, %d of them from her own shoulder\n", many, close);
    CHECK(close * 8 < many);
    CHECK(most({62, 62, 27}, {0, 1.2f, -30}, 2.9f) > 2.89f && most(nells, {0, 1.2f, -5}, 2.9f) < 2.16f);        // a hall is seen as a hall
    printf(failed ? "%d FAILED\n" : "rooms_eye: all good\n", failed);
    return failed != 0;
}
