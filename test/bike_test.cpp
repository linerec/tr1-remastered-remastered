// Offline test for bike_sim.cpp: the motorbike on a made-up level of 1024-unit sectors (walls, a kerb, a ramp, a
// ledge, a lamp post), and engine_voice.cpp: the engine's sound keeps its pitch and stays within range.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../src/bike_sim.h"
#include "../src/engine_voice.h"

using namespace trmod;
using namespace trmod::bike;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

struct Level : World {
    static constexpr int N = 64;
    int floor[N][N] = {};          // [x][z], units, 9999999 = wall
    float slope_z[N][N] = {};      // rise per unit of z inside the sector (up = negative y)
    bool steep[N][N] = {};
    struct Post { float x, z, r; };
    std::vector<Post> posts;
    Level() {
        for (int x = 0; x < N; ++x)
            for (int z = 0; z < N; ++z) floor[x][z] = x == 0 || z == 0 || x == N - 1 || z == N - 1 ? 9999999 : 0;
    }
    Ground at(float x, float, float z) override {
        Ground g;
        const int cx = static_cast<int>(std::floor(x / 1024)), cz = static_cast<int>(std::floor(z / 1024));
        if (cx < 0 || cz < 0 || cx >= N || cz >= N || floor[cx][cz] == 9999999) { g.wall = true; return g; }
        g.floor = floor[cx][cz] - slope_z[cx][cz] * (z - cz * 1024.0f);
        g.steep = steep[cx][cz];
        return g;
    }
    bool solid(float x, float, float z, float* dx, float* dz) override {
        for (const Post& p : posts) {
            const float ex = x - p.x, ez = z - p.z, d = std::sqrt(ex * ex + ez * ez);
            if (d >= p.r || d < 1) continue;
            *dx = ex / d * (p.r - d);
            *dz = ez / d * (p.r - d);
            return true;
        }
        return false;
    }
};

static bool sane(const State& s) {
    const float v[] = {s.x, s.z, s.yaw, s.yf, s.yr, s.speed, s.dir, s.turn, s.lean, s.rpm};
    for (float f : v) if (!std::isfinite(f) || std::fabs(f) > 1e6f) return false;
    return true;
}

int main(int argc, char**) {
    const Tuning t;
    const float k = 1024;
    {
        printf("the open road\n");
        Level l; State s;
        place(s, l, 5 * k, 0, 2 * k, 0);
        Input go; go.gas = 1;
        int to_half = 0, to_most = 0;
        for (int i = 1; i <= 300 && s.z < 60 * k; ++i) {
            step(s, go, l, t, -0.08f);
            if (!to_half && s.speed > t.top * 0.5f) to_half = i;
            if (!to_most && s.speed > t.top * 0.9f) to_most = i;
        }
        printf("    half speed after %d ticks, 90%% after %d, top %.0f, gear %d, %.0f rpm\n", to_half, to_most, s.speed, s.gear + 1, s.rpm);
        check(to_half > 10 && to_half < 40 && to_most > 40 && to_most < 150, "it gathers speed in a few seconds");
        check(std::fabs(s.x - 5 * k) < 2 && s.gear == 4, "straight on, up to fifth");
        State c = s; int n = 0;
        Input stop; stop.brake = 1;
        c.z = 5 * k;
        while (c.speed > 1 && n < 200) { step(c, stop, l, t, -0.08f); ++n; }
        check(n < 45 && c.z - 5 * k < 4 * k, "the brakes stop it within four blocks");
        for (int i = 0; i < 40; ++i) step(c, stop, l, t, -0.08f);
        check(c.speed < -15, "and held on, it backs up");
        Input none;
        for (int i = 0; i < 60; ++i) step(c, none, l, t, -0.08f);
        check(c.speed == 0 && std::fabs(c.lean + 0.08f) < 0.01f, "let go: it stands, leaning on her foot");
    }
    {
        printf("bends\n");
        Level l; State s;
        for (float want : {40.0f, 90.0f, 170.0f}) {
            place(s, l, 32 * k, 0, 32 * k, 0);
            s.speed = want;
            Input in; in.steer = 1;
            float x0 = 1e9f, x1 = -1e9f, lean = 0;
            for (int i = 0; i < 400; ++i) {
                in.gas = s.speed < want ? 1.0f : 0.0f;
                step(s, in, l, t, -0.08f);
                if (i > 60) { x0 = std::fmin(x0, s.x); x1 = std::fmax(x1, s.x); }
                lean = s.lean;
            }
            printf("    at %.0f: circle %.1f blocks across, lean %.0f degrees\n", want, (x1 - x0) / k, lean * 57.3f);
            if (want == 40) check((x1 - x0) < 2.2f * k, "slow: it turns round in two sectors");
            if (want == 170) check((x1 - x0) < 9 * k && lean > 0.5f, "fast: a wide bend, leaning in");
        }
        place(s, l, 32 * k, 0, 20 * k, 0);
        s.speed = 120;
        Input in; in.steer = -1; in.hand = true; in.gas = 0;
        float most = 0;
        for (int i = 0; i < 25; ++i) { step(s, in, l, t, 0); most = std::fmax(most, std::fabs(wrap(s.yaw - s.dir))); }
        printf("    rear brake: slides up to %.0f degrees\n", most * 57.3f);
        check(most > 0.25f && s.yaw < -0.6f, "the rear brake brings the back round");
    }
    {
        printf("walls\n");
        Level l;
        for (int deg = 0; deg < 90; deg += 5) {
            State s;
            place(s, l, 50 * k, 0, 20 * k, (90 - deg) / 57.29578f);   // the wall is at x 63
            Input go; go.gas = 1;
            float lost = 0, zmax = 0;
            bool in_wall = false;
            for (int i = 0; i < 260; ++i) {
                step(s, go, l, t, 0);
                lost = std::fmax(lost, s.crash);
                zmax = std::fmax(zmax, s.z);
                const float sx = std::sin(s.yaw) * 480, sz = std::cos(s.yaw) * 480;
                if (s.x + sx > 63 * k || s.x > 63 * k - 90 || s.z + sz > 63 * k) in_wall = true;
                if (!sane(s)) { check(false, "numbers"); break; }
            }
            if (in_wall) { printf("    %d degrees: went into the wall\n", deg); ++g_fail; }
            if (deg == 0) check(lost > 60, "head on: a crash");
            if (deg == 40) check(lost == 0 && s.speed > 100 && zmax > 40 * k, "at 40 degrees from square it goes on along it");
            if (deg == 60) check(lost == 0 && s.speed > 100 && zmax > 45 * k, "at a narrow angle it hardly slows");
        }
        check(true, "eighteen angles, never inside the wall");
        {
            State n;
            place(n, l, 62.4f * k, 0, 20 * k, kPi / 2);
            Input away; away.gas = 1; away.steer = 1;
            int ticks = 0;
            while (ticks < 200 && n.speed < 60) {
                step(n, away, l, t, 0);
                if (++ticks % 10 == 0 && argc > 1) printf("      %d: %.2f %.2f yaw %.0f dir %.0f speed %.1f turn %.3f\n", ticks, n.x / k, n.z / k, n.yaw * 57.3f, n.dir * 57.3f, n.speed, n.turn);
            }
            printf("    nose to the wall, away with gas and bars alone: %d ticks\n", ticks);
            check(ticks < 45, "it gets away from a wall without reversing");
        }
        for (int up = 1; up <= 2; ++up) {                               // moving off on a hill, one and two clicks a block
            Level m; State n;
            for (int x = 1; x < 63; ++x)
                for (int z = 1; z < 63; ++z) { m.floor[x][z] = -256 * up * z; m.slope_z[x][z] = 0.25f * up; }
            place(n, m, 20 * k, -256.0f * up * 22, 22 * k, 0);
            Input none, on; on.gas = 1;
            n.speed = -3;
            step(n, none, m, t, 0);
            int ticks = 0;
            while (ticks < 300 && n.z < 30 * k) { step(n, on, m, t, 0); ++ticks; }
            printf("    up a hill of %d: 8 blocks after %d ticks, speed %.0f\n", up, ticks, n.speed);
            check(ticks < 150, "it moves off up a hill");
        }
        for (int hill = -2; hill <= 2; ++hill)                          // getting off: a stand first, from any speed
            for (float from : {210.0f, 60.0f, -24.0f}) {
                Level m; State n;
                for (int x = 1; x < 63; ++x)
                    for (int z = 1; z < 63; ++z) { m.floor[x][z] = -256 * hill * z; m.slope_z[x][z] = 0.25f * hill; }
                place(n, m, 20 * k, -256.0f * hill * 30, 30 * k, 0);
                n.speed = from;
                int ticks = 0, stood = 0;
                while (ticks < 300 && stood < 10) { step(n, halt(n), m, t, 0); ++ticks; stood = std::fabs(n.speed) < 1 ? stood + 1 : 0; }
                printf("    to a stand from %.0f, hill %d: %d ticks, %.1f blocks on\n", from, hill, ticks - 10, n.z / k - 30);
                check(stood == 10 && ticks < (hill == -2 ? 90 : 60), "it stops, and stays");   // (fast down a steep hill its wheels leave the ground)
            }
        for (int off = -60; off <= 60; off += 40) {                     // somebody stands in the way
            Level m; State n;
            m.posts.push_back({20 * k, 24 * k, 300});
            place(n, m, 20 * k + off, 0, 22 * k, 0);
            Input on; on.gas = 1;
            int ticks = 0;
            while (ticks < 300 && n.z < 26 * k) { step(n, on, m, t, 0); ++ticks; }
            printf("    a person %d off the middle: past after %d ticks\n", off, ticks);
            check(ticks < 130 && sane(n), "it goes round somebody in the way");
        }
        State s;
        l.posts.push_back({20 * k, 30 * k, 90});
        place(s, l, 20 * k + 60, 0, 22 * k, 0);
        Input go; go.gas = 0.6f;
        bool through = false;
        for (int i = 0; i < 200; ++i) {
            step(s, go, l, t, 0);
            if (std::hypot(s.x - 20 * k, s.z - 30 * k) < 85) through = true;
        }
        check(!through, "a lamp post stops it");
        printf("    ends at %.1f %.1f, yaw %.0f\n", s.x / k, s.z / k, s.yaw * 57.3f);
    }
    {
        printf("ground\n");
        Level l;
        for (int x = 0; x < Level::N; ++x) for (int z = 20; z < 60; ++z) l.floor[x][z] = x && x < 63 ? -256 : 9999999;
        State s;
        place(s, l, 10.5f * k, 0, 10 * k, 0);
        Input go; go.gas = 1;
        float crash = 0, top = 0;
        for (int i = 0; i < 160; ++i) { step(s, go, l, t, 0); crash = std::fmax(crash, s.crash); top = std::fmin(top, s.y()); }
        printf("    kerb: y %.0f, highest %.0f, speed %.0f\n", s.y(), top, s.speed);
        check(crash == 0 && std::fabs(s.y() + 256) < 1 && top > -460, "up a kerb of one click without a stop");
        for (int x = 1; x < 63; ++x) for (int z = 20; z < 60; ++z) l.floor[x][z] = -512;
        place(s, l, 10.5f * k, 0, 15 * k, 0);
        for (int i = 0; i < 160; ++i) step(s, go, l, t, 0);
        check(s.z < 20 * k, "not up two clicks");
        // a ramp of half a click to the quarter, up 5 sectors, then a drop
        for (int x = 1; x < 63; ++x)
            for (int z = 20; z < 60; ++z) {
                const int up = z < 25 ? z - 20 : 0;
                l.floor[x][z] = z < 25 ? -256 * up : 0;
                l.slope_z[x][z] = z < 25 ? 0.25f : 0.0f;
            }
        place(s, l, 10.5f * k, 0, 12 * k, 0);
        float pitch = 0, land = 0; int air = 0;
        for (int i = 0; i < 170 && s.z < 55 * k; ++i) {
            step(s, go, l, t, 0);
            if (s.z < 24 * k) pitch = std::fmax(pitch, s.pitch());
            if (!s.ground()) ++air;
            land = std::fmax(land, s.landed);
        }
        printf("    ramp: pitch %.0f, %d ticks in the air, landed at %.0f\n", pitch * 57.3f, air, land);
        check(pitch > 0.2f && pitch < 0.35f && air > 8 && land > 30 && s.ground() && std::fabs(s.y()) < 1, "up a ramp, off its end, down again");
        for (int x = 1; x < 63; ++x) for (int z = 20; z < 60; ++z) { l.slope_z[x][z] = 0; l.floor[x][z] = 9000; }
        place(s, l, 10.5f * k, 0, 15 * k, 0);
        for (int i = 0; i < 120; ++i) step(s, go, l, t, 0);
        check(s.z < 20 * k && std::fabs(s.y()) < 1, "it stops at a cliff");
        float y = 1;
        check(room_beside(s, l, -1, 512, &y) && y == 0, "room to get off");
        place(s, l, 1.3f * k, 0, 10 * k, 0);
        check(!room_beside(s, l, -1, 512, &y) && room_beside(s, l, 1, 512, &y), "by a wall: only on the other side");
    }
    {
        printf("anything goes\n");
        Level l;
        srand(7);
        for (int x = 1; x < 63; ++x)
            for (int z = 1; z < 63; ++z) {
                const int r = rand() % 12;
                l.floor[x][z] = r == 0 ? 9999999 : r < 3 ? -256 : r == 3 ? 256 : r == 4 ? -1024 : 0;
            }
        for (int x = 28; x < 36; ++x) for (int z = 28; z < 36; ++z) l.floor[x][z] = 0;
        bool ok = true;
        int stuck = 0;
        for (int run = 0; run < 40; ++run) {
            State s;
            place(s, l, 32 * k, 0, 32 * k, run * 0.157f);
            Input in;
            float px = s.x, pz = s.z;
            for (int i = 0; i < 900; ++i) {
                if (i % 23 == 0) { in.steer = (rand() % 201 - 100) / 100.0f; in.gas = (rand() % 4) ? 1.0f : 0.0f; in.brake = in.gas > 0 ? 0.0f : 1.0f; in.hand = rand() % 9 == 0; }
                step(s, in, l, t, 0);
                if (!sane(s)) ok = false;
                if (l.at(s.x, 0, s.z).wall) ok = false;
            }
            if (std::hypot(s.x - px, s.z - pz) < 200) ++stuck;
        }
        printf("    40 wild rides: %d ended where they began\n", stuck);
        check(ok, "never in a wall, no bad numbers");
    }
    {
        printf("the engine's sound\n");
        EngineVoice v;
        EngineSound e;
        e.on = true; e.gain = 1;
        for (float rpm : {1050.0f, 3000.0f, 6300.0f}) {
            e.rpm = rpm; e.load = rpm > 2000 ? 1.0f : 0.0f;
            std::vector<float> l(44100 * 2), r(44100 * 2);
            for (size_t i = 0; i < l.size(); i += 2940) v.render(&l[i], &r[i], 2940, e);
            double sum = 0, peak = 0;
            for (size_t i = 44100; i < l.size(); ++i) { sum += l[i] * l[i]; peak = std::fmax(peak, std::fabs(l[i])); }
            // the firing pitch (one bang a turn): the best match of the sound with itself
            const int period = static_cast<int>(44100 * 60 / rpm);
            double best = 0; int at = 0;
            for (int lag = period / 2 + 20; lag < period * 3 / 2; ++lag) {
                double c = 0;
                for (size_t i = 44100; i + lag < l.size(); i += 3) c += l[i] * l[i + lag];
                if (c > best) { best = c; at = lag; }
            }
            printf("    %.0f rpm: rms %.0f, peak %.0f, period %d (%d)\n", rpm, std::sqrt(sum / 44100), peak, at, period);
            check(peak < 32000 && std::sqrt(sum / 44100) > 300 && std::abs(at - period) < period / 12, "level and pitch");
        }
        e.on = false;
        std::vector<float> l(44100), r(44100);
        for (size_t i = 0; i < l.size(); i += 2940) v.render(&l[i], &r[i], 2940, e);
        check(std::fabs(l.back()) < 1, "off: silent");
    }
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
