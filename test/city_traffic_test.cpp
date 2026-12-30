// Offline tests, the benchmark and the replay of the city's traffic and walkers, on a real city file.
//     city_traffic_test CITY.trc                       every test, ends with RESULT
//     city_traffic_test CITY.trc run MINUTES HOUR X Z  a run round one place (blocks), with the numbers of every minute
//     city_traffic_test CITY.trc record OUT MINUTES HOUR X Z [every]   the same, written down for replay.py
#define _CRT_SECURE_NO_WARNINGS
#include "../src/city_traffic.h"
#include "../src/city_walkers.h"
#include <algorithm>
#include <chrono>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include <cstdlib>

using namespace trmod;
using namespace trmod::traffic;
namespace {
constexpr float M = kMetre;
city::File file;
country::Field land;                                    // GYM.LND, named by GYM_LND; without it the country is flat
int failures = 0;
void must(bool ok, const char* text) {
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", text);
    if (!ok) ++failures;
}
// Milliseconds this thread has really worked: whatever else the machine is doing is not our fault.
double now_ms() {
    static double per_ms = 0;
    unsigned long long c = 0;
    if (per_ms == 0) {
        using namespace std::chrono;
        const auto t0 = steady_clock::now();
        const unsigned long long c0 = __rdtsc();
        while (duration<double, std::milli>(steady_clock::now() - t0).count() < 60) {}
        per_ms = double(__rdtsc() - c0) / duration<double, std::milli>(steady_clock::now() - t0).count();
    }
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return double(c) / per_ms;
}

struct Box { float x, z, hx, hz, half, front, rear; };
Box box_of(const Vehicle& v) {
    const Shape& b = shape(v.kind);
    return {v.now.x, v.now.z, sinf(v.now.yaw), cosf(v.now.yaw), b.half, b.base * .5f + b.front, b.base * .5f + b.rear};
}
// How deep two boxes are in each other: 0 apart.
float overlap(const Box& a, const Box& b) {
    float least = 1e9f;
    const Box* p[2] = {&a, &b};
    for (int k = 0; k < 2; ++k) {
        const Box& u = *p[k];
        const Box& v = *p[1 - k];
        const float ml = (v.front - v.rear) * .5f, len = (v.front + v.rear) * .5f, ul = (u.front - u.rear) * .5f,
                    ulen = (u.front + u.rear) * .5f;
        const float dx = v.x + v.hx * ml - u.x - u.hx * ul, dz = v.z + v.hz * ml - u.z - u.hz * ul;
        const float c = fabsf(u.hx * v.hx + u.hz * v.hz), s = fabsf(u.hx * v.hz - u.hz * v.hx);
        least = (std::min)(least, ulen + c * len + s * v.half - fabsf(dx * u.hx + dz * u.hz));
        least = (std::min)(least, u.half + s * len + c * v.half - fabsf(dx * u.hz - dz * u.hx));
    }
    return least > 0 ? least : 0;
}

// Whom does everybody wait for in the end?
std::vector<float> stood;
void roots(const Net& net, const Traffic& t) {
    static const char* names[] = {"nobody", "follows",    "lights",     "no room",    "people", "in junction",
                                  "no gap", "politeness", "wrong lane", "in the way", "sirens"};
    std::vector<int> count(t.size(), 0);
    for (int i = 0; i < t.size(); ++i) {
        if (t[i].doing != Driving || stood[i] < float(atof(getenv("STUCK")))) continue;
        int k = i;
        for (int n = 0; n < 60 && t[k].whom >= 0 && t[k].why != People && t[k].doing == Driving && t[k].why != Nobody &&
                        t[t[k].whom].speed < 1 * M;
             ++n)
            k = t[k].whom;
        ++count[k];
    }
    std::vector<int> order;
    for (int i = 0; i < t.size(); ++i) if (count[i]) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return count[a] > count[b]; });
    for (size_t k = 0; k < order.size() && k < 7; ++k) {
        const Vehicle& v = t[order[k]];
        const Lane& l = net.lanes[v.lane];
        printf("      %2d wait for %d (kind %d doing %d) at %.1f %.1f lane %d kind %d joint %d(%d): %s of %d, %.0f s\n",
               count[order[k]], order[k], v.kind, v.doing, v.now.x / kBlock, v.now.z / kBlock, v.lane, l.kind, l.joint,
               net.joints[l.joint].kind, names[v.why], v.whom, stood[order[k]]);
    }
}

// Where the time is lost: seconds stood, by what the first of the queue waits for and on which lane.
struct Loss { int why, lane; float all; };
std::vector<Loss> losses;
void lose(const Traffic& t) {
    for (int i = 0; i < t.size(); ++i) {
        if (t[i].doing != Driving || stood[i] < 5) continue;
        int k = i;
        for (int n = 0;
             n < 60 && t[k].whom >= 0 && t[k].why == Follows && t[k].doing == Driving && t[t[k].whom].speed < 1 * M;
             ++n)
            k = t[k].whom;
        auto it = std::find_if(losses.begin(), losses.end(),
                               [&](const Loss& q) { return q.why == t[k].why && q.lane == t[k].lane; });
        if (it == losses.end()) losses.push_back({t[k].why, t[k].lane, 1}); else it->all += 1;
    }
}
void lost(const Net& net) {
    static const char* names[] = {"nobody", "follows",    "lights",     "no room",    "people", "in junction",
                                  "no gap", "politeness", "wrong lane", "in the way", "sirens"};
    float by[11]{};
    for (const Loss& q : losses) by[q.why] += q.all;
    printf("time lost:");
    for (int i = 0; i < 11; ++i) if (by[i] > 0) printf(" %s %.0f", names[i], by[i]);
    printf("\n");
    std::sort(losses.begin(), losses.end(), [](const Loss& a, const Loss& b) { return a.all > b.all; });
    for (size_t i = 0; i < losses.size() && i < 14; ++i) {
        const Lane& l = net.lanes[losses[i].lane];
        const Point& p = net.points[l.first + l.count - 1];
        printf("    %6.0f s %-11s lane %4d kind %d to joint %3d (%d) at %.0f %.0f\n", losses[i].all,
               names[losses[i].why], losses[i].lane, l.kind, l.joint, net.joints[l.joint].kind, p.x / kBlock,
               p.z / kBlock);
    }
}

struct Watch {                              // what is counted over a run
    float deepest = 0;
    int touching = 0, pairs = 0, off_road = 0, people_hit = 0;
    double cars_ms = 0, walk_ms = 0, cars_worst = 0, walk_worst = 0;
    int steps = 0, most_cars = 0, most_people = 0;
    double sum_cars = 0, sum_people = 0;
    float worst_x = 0, worst_z = 0;

    struct Touch { uint64_t key; float deep, when, x, z; int la, lb; };
    std::vector<Touch> seen;
    std::vector<std::pair<int, int>> off;           // where wheels left the road, by squares of four blocks

    void cars(const Net& net, const Traffic& t, bool say) {
        static std::vector<std::pair<int, Box>> all;
        all.clear();
        for (int i = 0; i < t.size(); ++i) if (t[i].doing != Nothing) all.push_back({i, box_of(t[i])});
        for (size_t i = 0; i < all.size(); ++i)
            for (size_t j = 0; j < i; ++j) {
                const float dx = all[i].second.x - all[j].second.x, dz = all[i].second.z - all[j].second.z;
                if (dx * dx + dz * dz > 11 * M * 11 * M) continue;
                const float d = overlap(all[i].second, all[j].second);
                if (d <= .04f * M) continue;
                ++touching;
                const Vehicle& p = t[all[i].first];
                const Vehicle& q = t[all[j].first];
                const uint64_t key = uint64_t((std::min)(p.id, q.id)) << 32 | (std::max)(p.id, q.id);
                auto known = std::find_if(seen.begin(), seen.end(), [&](const Touch& o) { return o.key == key; });
                if (known != seen.end()) known->deep = (std::max)(known->deep, d);
                else {
                    seen.push_back({key, d, steps * kStep, p.now.x, p.now.z, p.lane, q.lane});
                    ++pairs;
                    if (say && pairs <= 40)
                        printf(
                            "    %.1f s: %u (%d %d, %.1f m/s, lane %d) and %u (%d %d, %.1f m/s, lane %d) touch "
                            "at %.1f %.1f, %.2f m\n",
                            steps * kStep, p.id, p.kind, p.doing, p.speed / M, p.lane, q.id, q.kind, q.doing,
                            q.speed / M, q.lane, p.now.x / kBlock, p.now.z / kBlock, d / M);
                }
                if (say && d > .5f * M && d > deepest) {
                    char line[600];
                    t.explain(all[i].first, line, sizeof line);
                    printf("    DEEP %.1f s %.2f m at %.1f %.1f: %s\n", steps * kStep, d / M, p.now.x / kBlock, p.now.z / kBlock, line);
                    t.explain(all[j].first, line, sizeof line);
                    printf("        and %s\n", line);
                }
                if (d > deepest) { deepest = d; worst_x = p.now.x; worst_z = p.now.z; }
            }
        for (const auto& c : all) {         // the wheels
            const Shape& b = shape(t[c.first].kind);
            for (int k = 0; k < 4; ++k) {
                const float l = k & 1 ? b.base * .5f : -b.base * .5f, w = (k & 2 ? 1 : -1) * (b.half - .15f * M);
                const float x = c.second.x + c.second.hx * l + c.second.hz * w,
                            z = c.second.z + c.second.hz * l - c.second.hx * w;
                bool on = false;                // the raster's cells are half a metre wide
                for (int e = 0; e < 5 && !on; ++e) {
                    const int s = net.lies(x + (e == 1   ? 130.f
                                                : e == 2 ? -130.f
                                                         : 0),
                                           z + (e == 3   ? 130.f
                                                : e == 4 ? -130.f
                                                         : 0));
                    on = s < 0 || s & 8;
                }
                if (!on) {
                    ++off_road;
                    const int at = int(c.second.x / 4096) * 256 + int(c.second.z / 4096);
                    auto it = std::find_if(off.begin(), off.end(), [&](const auto& q) { return q.first == at; });
                    if (it == off.end()) off.push_back({at, 1}); else ++it->second;
                }
            }
        }
    }
};

int run(int argc, char** argv, bool record) {
    std::string why;
    Net net;
    net.land = land.h.empty() ? nullptr : &land;
    if (!net.bind(file, why)) { printf("%s\n", why.c_str()); return 1; }
    const char* out = record ? argv[3] : nullptr;
    char** a = argv + (record ? 4 : 3);
    const int n = argc - (record ? 4 : 3);
    const float minutes = n > 0 ? float(atof(a[0])) : 5.f, hour = n > 1 ? float(atof(a[1])) : 8.4f;
    Scene w;
    w.x = (n > 2 ? float(atof(a[2])) : 215.f) * kBlock;
    w.z = (n > 3 ? float(atof(a[3])) : 270.f) * kBlock;
    const int every = n > 4 ? atoi(a[4]) : 6;
    w.hour = hour;
    Settings s;
    if (getenv("MOST")) s.most = atoi(getenv("MOST"));
    if (getenv("REACH")) s.reach = float(atof(getenv("REACH"))) * kBlock;
    if (getenv("FLOW")) s.flow = float(atof(getenv("FLOW")));
    if (getenv("SEED")) s.seed = uint32_t(atoi(getenv("SEED")));
    if (getenv("RAIN")) w.rain = float(atof(getenv("RAIN")));
    Traffic t;
    t.start(net, s);
    walkers::Walkers p;
    walkers::Settings ws;
    if (getenv("PEOPLE")) ws.most = atoi(getenv("PEOPLE"));
    if (getenv("WREACH")) ws.reach = float(atof(getenv("WREACH"))) * kBlock;
    ws.seed = s.seed;
    p.start(net, ws);
    FILE* f = nullptr;
    if (out && (fopen_s(&f, out, "wb") || !f)) return 1;
    Watch k;
    float last = 0;
    const int steps = int(minutes * 60 * 30);
    std::vector<Obstacle> none;
    for (int i = 0; i < steps; ++i) {
        const float clock =
            float(std::fmod(hour + (getenv("CLOCK") ? i * kStep * atof(getenv("CLOCK")) / 3600 : 0.), 24.));
        w.hour = getenv("RUSH") ? hour : clock;             // the drivers' hour may stand still
        const double t0 = now_ms();
        t.step(w);
        const double t1 = now_ms();
        walkers::Scene v;
        v.x = w.x; v.z = w.z; v.hour = clock; v.rain = w.rain;
        p.step(v, t);
        const double t2 = now_ms();
        ++k.steps;
        k.cars_ms += t1 - t0;
        k.walk_ms += t2 - t1;
        if (i > 30) {
            k.cars_worst = (std::max)(k.cars_worst, t1 - t0);
            k.walk_worst = (std::max)(k.walk_worst, t2 - t1);
        }
        k.cars(net, t, getenv("LOUD") != nullptr);
        if (getenv("TRACE")) {
            int ia = 0, ib = 0;
            float ta = 0, tb = 0;
            sscanf(getenv("TRACE"), "%d,%d,%f,%f", &ia, &ib, &ta, &tb);
            if (i * kStep >= ta && i * kStep <= tb && i % 6 == 0)
                for (int j = 0; j < t.size(); ++j)
                    if (t[j].doing != Nothing && (int(t[j].id) == ia || int(t[j].id) == ib)) {
                        char line[600];
                        t.explain(j, line, sizeof line);
                        printf("  %.1f (%.1f %.1f) %s\n", i * kStep, t[j].now.x / kBlock, t[j].now.z / kBlock, line);
                    }
        }
        if (getenv("TRACEW")) {
            int id = 0;
            float ta = 0, tb = 0;
            sscanf(getenv("TRACEW"), "%d,%f,%f", &id, &ta, &tb);
            const int j = p.slot_of(uint32_t(id));
            if (i * kStep >= ta && i * kStep <= tb && i % 10 == 0 && j >= 0) {
                char line[600];
                p.explain(j, line, sizeof line);
                printf("  %.1f road %d %s\n", i * kStep, net.lies(p[j].now.x, p[j].now.z) & 8, line);
            }
        }
        const Stats q = t.stats();
        stood.resize(size_t(t.size()), 0.f);
        for (int j = 0; j < t.size(); ++j)
            stood[j] = t[j].doing == Driving && fabsf(t[j].speed) < .3f * M ? stood[j] + kStep : 0.f;
        if (getenv("LOSS") && i % 30 == 0) lose(t);
        if (getenv("LAMPS")) {
            int ji = 0;
            float ta = 0, tb = 0;
            sscanf(getenv("LAMPS"), "%d,%f,%f", &ji, &ta, &tb);
            const Lamps& b = net.lamps[ji];
            if (i * kStep >= ta && i * kStep < tb && i % 60 == 0) {
                printf("  %.0f stage %d next %d part %d calls %x people %d t %.0f quiet %.0f pressed %.0f\n", i * kStep,
                       b.stage, b.next, b.part, b.calls, b.people, b.t, b.quiet, b.pressed);
                for (int j = 0; j < t.size(); ++j) {
                    if (t[j].doing != Driving || net.lanes[t[j].lane].joint != ji) continue;
                    const Lane& l = net.lanes[t[j].lane];
                    const Point& e = net.points[l.first + l.count - 1];
                    if (l.kind == 0 && hypotf(e.x - t[j].now.x, e.z - t[j].now.z) > 9 * M) continue;
                    char line[600];
                    t.explain(j, line, sizeof line);
                    printf("      stage %d %s\n", l.stage, line);
                }
            }
        }
        if (getenv("BOARD")) {
            int xi = 0;
            float ta = 0, tb = 0;
            sscanf(getenv("BOARD"), "%d,%f,%f", &xi, &ta, &tb);
            const CrossBoard& b = net.cross[xi];
            if (i * kStep >= ta && i * kStep < tb && i % 15 == 0)
                printf("  %.1f on %08x waiting %d held %.0f come %.1f %.1f relief %.1f asks %.0f\n", i * kStep, b.on,
                       b.waiting, b.held, b.come[0], b.come[1], b.relief, b.asks);
        }
        if (getenv("STILL"))
            for (int j = 0; j < t.size(); ++j)
                if (stood[j] >= atof(getenv("STILL")) && stood[j] < atof(getenv("STILL")) + kStep * .9f) {
                    char line[600];
                    t.explain(j, line, sizeof line);
                    printf("  %.0f s %s\n", i * kStep, line);
                    if (t[j].whom >= 0 && t[j].why != People) {
                        t.explain(t[j].whom, line, sizeof line);
                        printf("        for %s\n", line);
                    }
                }
        k.most_cars = (std::max)(k.most_cars, q.driving);
        k.sum_cars += q.driving;
        k.most_people = (std::max)(k.most_people, p.stats().out);
        k.sum_people += p.stats().out;
        if (f && i % every == 0) {
            const auto put = [&](const void* v_, size_t n_) { fwrite(v_, 1, n_, f); };
            uint32_t cars = 0, people = 0;
            for (int j = 0; j < t.size(); ++j) cars += t[j].doing != Nothing;
            for (int j = 0; j < p.size(); ++j) people += p[j].doing != walkers::Away;
            const float head[2] = {i * kStep, clock};
            put(head, 8);
            put(&cars, 4);
            put(&people, 4);
            for (int j = 0; j < t.size(); ++j) {
                const Vehicle& c = t[j];
                if (c.doing == Nothing) continue;
                const Shape& b = shape(c.kind);
                const float r[7] = {c.now.x, c.now.z, c.now.yaw, b.base * .5f + b.front, b.base * .5f + b.rear,
                                    b.half,  c.speed};
                const uint32_t e[3] = {c.tint, c.id, uint32_t(c.kind) | c.doing << 8 | c.lamps << 16 | c.blink << 24};
                put(r, sizeof r);
                put(e, sizeof e);
            }
            for (int j = 0; j < p.size(); ++j) {
                const walkers::Walker& c = p[j];
                if (c.doing == walkers::Away) continue;
                const float r[4] = {c.now.x, c.now.z, c.now.yaw, c.speed};
                const uint32_t e[2] = {c.look, uint32_t(c.doing) | c.mood << 8 | (c.extra << 16)};
                put(r, sizeof r);
                put(e, sizeof e);
            }
            const uint32_t lit = net.joints.n;
            put(&lit, 4);
            for (uint32_t j = 0; j < lit; ++j) {
                uint8_t asp[6]{};
                if (net.joints[j].kind == Lights) {
                    for (int g = 0; g < 5; ++g) asp[g] = uint8_t(net.aspect(int(j), g));
                    asp[5] = net.walkers_go(int(j), 0);
                }
                put(asp, 6);
            }
        }
        if (i % 1800 == 1799) {
            const walkers::Stats& e = p.stats();
            printf(
                "%4d min %05.2f h: %3d driving (of %d, %d in the country) %3d parked %3d queued, %4.1f m/s, longest halt %4.0f s, "
                "born %d left %d dissolved %d | %4d people, %d waiting, %d stuck, %d queueing | touch %d\n",
                (i + 1) / 1800, clock, q.driving, q.wanted, q.country, q.parked, q.queued,
                (q.travelled - last) / M / 60 / (std::max)(q.driving, 1), q.longest, q.born, q.left, q.dissolved, e.out,
                e.waiting, e.stuck, e.queueing, k.pairs);
            fflush(stdout);
            last = q.travelled;
            if (getenv("STUCK")) roots(net, t);
            if (getenv("WHO")) {
                const int xi = atoi(getenv("WHO"));
                printf("   crossing %d on %08x waiting %d held %.0f come %.1f relief %.1f asks %.0f kind %d joint %d\n",
                       xi, net.cross[xi].on, net.cross[xi].waiting, net.cross[xi].held,
                       (std::min)(net.cross[xi].come[0], net.cross[xi].come[1]), net.cross[xi].relief,
                       net.cross[xi].asks, net.crossings[xi].kind, net.crossings[xi].joint);
                for (int j = 0; j < p.size(); ++j) {
                    char line[600], key[40];
                    if (p[j].doing == walkers::Away) continue;
                    p.explain(j, line, sizeof line);
                    snprintf(key, sizeof key, "way %d ", net.crossings[xi].way);
                    if (strstr(line, key)) printf("      %s\n", line);
                }
            }
            if (getenv("ASTRAY")) {
                int shown = 0;
                for (int j = 0; j < p.size() && shown < atoi(getenv("ASTRAY")); ++j) {
                    char line[600];
                    if (p[j].doing == walkers::Away) continue;
                    const float x = p[j].now.x, z = p[j].now.z;
                    if (!(net.lies(x, z) & 8) || !(net.lies(x + 150, z) & 8) || !(net.lies(x - 150, z) & 8) ||
                        !(net.lies(x, z + 150) & 8) || !(net.lies(x, z - 150) & 8))
                        continue;
                    p.explain(j, line, sizeof line);
                    if (!strstr(line, " crossing") && strstr(line, "over -1") && !strstr(line, "doing 5")) {
                        printf("      %s\n", line);
                        ++shown;
                    }
                }
            }
            if (getenv("LOST")) {
                int shown = 0;
                for (int j = 0; j < p.size() && shown < atoi(getenv("LOST")); ++j) {
                    char line[600];
                    if (p[j].doing == walkers::Away) continue;
                    p.explain(j, line, sizeof line);
                    const char* found = strstr(line, "stuck ");
                    if (found && atof(found + 6) > 8) { printf("      %s\n", line); ++shown; }
                }
            }
            if (getenv("STUCK") && atof(getenv("STUCK")) > 60)
                for (int j = 0; j < t.size(); ++j)
                    if (stood[j] > atof(getenv("STUCK"))) {
                        char line[600];
                        t.explain(j, line, sizeof line);
                        printf("      %s\n", line);
                    }
        }
    }
    if (f) fclose(f);
    printf("vehicles: mean %.0f most %d, %.3f ms a step, worst %.2f; people: mean %.0f most %d, %.3f ms, worst %.2f\n",
           k.sum_cars / k.steps, k.most_cars, k.cars_ms / k.steps, k.cars_worst, k.sum_people / k.steps, k.most_people,
           k.walk_ms / k.steps, k.walk_worst);
    if (getenv("LOSS")) lost(net);
    printf("pairs of vehicles that touched %d, deepest %.2f m at %.0f %.0f; wheels off the road %d of %d\n", k.pairs,
           k.deepest / M, k.worst_x / kBlock, k.worst_z / kBlock, k.off_road, int(k.sum_cars * 4));
    std::sort(k.seen.begin(), k.seen.end(), [](const auto& x, const auto& y) { return x.deep > y.deep; });
    for (size_t i = 0; i < k.seen.size() && i < 12 && k.seen[i].deep > .15f * M; ++i)
        printf("    %u and %u, %.2f m, from %.1f s at %.1f %.1f, lanes %d %d\n", uint32_t(k.seen[i].key >> 32),
               uint32_t(k.seen[i].key), k.seen[i].deep / M, k.seen[i].when, k.seen[i].x / kBlock, k.seen[i].z / kBlock,
               k.seen[i].la, k.seen[i].lb);
    std::sort(k.off.begin(), k.off.end(), [](const auto& x, const auto& y) { return x.second > y.second; });
    for (size_t i = 0; i < k.off.size() && i < 6; ++i)
        printf("    %d wheel steps near %d %d\n", k.off[i].second, k.off[i].first / 256 * 4 + 2,
               k.off[i].first % 256 * 4 + 2);
    const walkers::Stats& e = p.stats();
    printf("people: %d trips done, %d in a road without a crossing, %d run over, most stuck at once %d\n", e.arrived,
           e.astray, e.hit, e.most_stuck);
    return 0;
}
}

#include "city_traffic_cases.inl"

int main(int argc, char** argv) {
    std::string why;
    setvbuf(stdout, nullptr, _IONBF, 0);
    const char* name = argc > 1 ? argv[1] : getenv("CITY_TRC");
    if (argc < 2 && !getenv("FULL")) _putenv_s("QUICK", "1");              // among all the other tests: three minutes
    if (!name) { printf("no city file given\nRESULT skipped, ALL PASS\n"); return 0; }
    const std::wstring wide(name, name + strlen(name));
    if (!file.load(wide.c_str(), why)) { printf("%s\nRESULT FAIL\n", why.c_str()); return 1; }
    if (const char* lnd = getenv("GYM_LND")) {
        FILE* f = nullptr;
        std::vector<uint8_t> b;
        if (!fopen_s(&f, lnd, "rb") && f) {
            uint8_t part[65536];
            for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;) b.insert(b.end(), part, part + n);
            fclose(f);
        }
        uint32_t phd = 0;
        if (b.size() > 60) memcpy(&phd, b.data() + 24, 4);
        const char* bad = country::parse(b.data(), b.size(), phd, land);
        if (bad) printf("GYM.LND: %s\n", bad);
    }
    if (argc > 2 && !strcmp(argv[2], "run")) return run(argc, argv, false);
    if (argc > 3 && !strcmp(argv[2], "record")) return run(argc, argv, true);
    cases();
    printf("RESULT %s\n", failures ? "FAIL" : "ALL PASS");
    return failures ? 1 : 0;
}

#include "stubs_fight.h"
