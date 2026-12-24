// Where can Lara get to in Kingsmere and not get away again? Walks the city file as the game does (foot_search.h: her own
// steps, leaps, falls, vaults, swimming), from a pavement outwards, and names every place from which no way leads back.
//   cl /std:c++17 /O2 /EHsc /MT /external:Ilib\jolt /external:W0 tools\stuck.cpp src\city_physics.cpp build\jolt.lib user32.lib
//   stuck CITY.TRC [x0 z0 x1 z1, blocks of the city] [cell=320] [start=x,z]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "../src/city_data.h"
#include "../src/city_physics.h"
#include "../src/foot_search.h"
using namespace trmod;
using namespace trmod::cityphys;

namespace trmod { void log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); } }
static city::File file;
static const void* section(const char* tag, size_t& n) { return file.get<uint8_t>(tag, n); }

using namespace trmod::foot;
static float cell = 320;
struct Node { float x, y, z; int cx, cz; bool swims; int from; char how; };
static std::vector<Node> node;
static std::vector<std::pair<int, int>> way;            // from, to
static std::unordered_map<uint64_t, std::vector<int>> at;
static float bound[4];

static int visit(float x, float y, float z, bool swims, int from, char how, std::vector<int>& next) {
    if (x < bound[0] || z < bound[1] || x > bound[2] || z > bound[3]) return -1;
    const int cx = int(x / cell), cz = int(z / cell);
    auto& here = at[uint64_t(uint32_t(cx)) << 32 | uint32_t(cz)];
    for (int k : here) if (node[size_t(k)].swims == swims && std::fabs(node[size_t(k)].y - y) < 200) { if (k != from) way.push_back({from, k}); return k; }
    const int k = int(node.size());
    node.push_back({x, y, z, cx, cz, swims, from, how});
    here.push_back(k);
    if (from >= 0) way.push_back({from, k});
    next.push_back(k);
    return k;
}
int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::string why;
    std::wstring path(argv[1], argv[1] + strlen(argv[1]));
    if (!file.load(path.c_str(), why) || !load(section, why)) { printf("no city: %s\n", why.c_str()); return 1; }
    const float side = file.size * 1024.f;
    float sx = 260 * 1024.f, sz = 256 * 1024.f;
    bound[0] = bound[1] = 700; bound[2] = bound[3] = side - 700;
    int n = 0;
    for (int i = 2; i < argc; ++i) {
        if (!strncmp(argv[i], "cell=", 5)) cell = float(atof(argv[i] + 5));
        else if (!strncmp(argv[i], "start=", 6)) { float a = 0, b = 0; if (sscanf_s(argv[i] + 6, "%f,%f", &a, &b) == 2) { sx = a * 1024; sz = b * 1024; } }
        else if (n < 4) bound[n++] = float(atof(argv[i]) * 1024);
    }
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<int> open, next;
    visit(sx, floor_of(sx, 0, sz, kProp), sz, false, -1, '0', open);
    size_t done = 0;
    while (!open.empty()) {
        next.clear();
        for (const int k : open) {
            const Node a = node[size_t(k)];
            ++done;
            for (int d = 0; d < 8; ++d) {
                const Spot from{a.x, a.y, a.z, a.swims};
                Spot to;
                char how = 'w';
                const bool went = go(from, d, cell, to, how);
                if (went) visit(to.x, to.y, to.z, to.swims, k, how, next);
                if ((!went || how != 'w') && leap(from, d, to)) visit(to.x, to.y, to.z, to.swims, k, 'j', next);
            }
            if (done % 200000 == 0) { printf("  %zu places looked at, %zu known, %.0f s\n", done, node.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); fflush(stdout); }
        }
        std::swap(open, next);
    }
    // Who jumps on the spot and is thrown aside: her head comes into a house from below, or she stands in something.
    {
        struct Fling { float x, y, z, up, far_; };
        std::vector<Fling> all;
        for (const Node& a : node) {
            if (a.swims) continue;
            Fling w{a.x, a.y, a.z, 0, 0};
            for (float up = 0; up < 880; up += 80) {
                Walk s;
                s.from[0] = s.to[0] = a.x; s.from[1] = s.to[1] = a.y + up; s.from[2] = s.to[2] = a.z;
                s.radius = 105; s.climb = up > 0 ? kLeap : kProp; s.height = kTall; s.who = -1;
                const Stand t = slide(s);
                const float d = t.stuck ? 9999.f : std::hypot(t.pos[0] - a.x, t.pos[2] - a.z);
                if (d > w.far_) { w.far_ = d; w.up = up; }
                if (t.over < a.y + up + kTall) break;                   // higher she does not get
            }
            if (w.far_ > 250) all.push_back(w);
        }
        std::sort(all.begin(), all.end(), [](const Fling& a, const Fling& b) { return a.far_ > b.far_; });
        size_t held = 0;
        for (const auto& w : all) held += w.far_ > 9000;
        printf("jumping on the spot: at %zu of %zu places she is moved more than 250 units (%zu of them: no room at all)\n", all.size(), node.size(), held);
        std::vector<Fling> shown;
        for (const auto& w : all) {
            bool near_ = false;
            for (const auto& s : shown) near_ |= std::hypot(s.x - w.x, s.z - w.z) < 12 * 1024;
            if (near_ || shown.size() >= 40) continue;
            shown.push_back(w);
            printf("    %7.2f %7.2f feet %5.0f: %5.0f aside when %3.0f up\n", w.x / 1024, w.z / 1024, w.y, w.far_, w.up);
        }
    }
    // Backwards from the pavement: who can get back?
    std::vector<int> head(node.size(), -1), link(way.size());
    for (size_t i = 0; i < way.size(); ++i) { link[i] = head[size_t(way[i].second)]; head[size_t(way[i].second)] = int(i); }
    std::vector<char> back(node.size(), 0);
    std::vector<int> stack{0};
    back[0] = 1;
    while (!stack.empty()) {
        const int k = stack.back();
        stack.pop_back();
        for (int e = head[size_t(k)]; e >= 0; e = link[size_t(e)]) if (!back[size_t(way[size_t(e)].first)]) { back[size_t(way[size_t(e)].first)] = 1; stack.push_back(way[size_t(e)].first); }
    }
    size_t lost = 0;
    for (char b : back) lost += !b;
    printf("%zu places, %zu ways, %zu without a way back, %.0f s\n", node.size(), way.size(), lost, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    // By neighbourhood: which belong together, and how she gets in.
    std::vector<int> group(node.size(), -1);
    std::vector<std::vector<int>> to(node.size());
    for (const auto& e : way) if (!back[size_t(e.first)] && !back[size_t(e.second)]) { to[size_t(e.first)].push_back(e.second); to[size_t(e.second)].push_back(e.first); }
    struct Trap { size_t size; float x0, x1, z0, z1, y0, y1; int in; bool swims; };
    std::vector<Trap> trap;
    for (size_t i = 0; i < node.size(); ++i) if (!back[i] && group[i] < 0) {
        Trap t{0, 1e9f, -1e9f, 1e9f, -1e9f, 1e9f, -1e9f, -1, false};
        std::vector<int> st{int(i)};
        group[i] = int(trap.size());
        while (!st.empty()) {
            const int k = st.back();
            st.pop_back();
            const Node& a = node[size_t(k)];
            ++t.size;
            t.swims |= a.swims;
            t.x0 = (std::min)(t.x0, a.x); t.x1 = (std::max)(t.x1, a.x); t.z0 = (std::min)(t.z0, a.z); t.z1 = (std::max)(t.z1, a.z); t.y0 = (std::min)(t.y0, a.y); t.y1 = (std::max)(t.y1, a.y);
            if (a.from >= 0 && back[size_t(a.from)] && t.in < 0) t.in = k;
            for (int j : to[size_t(k)]) if (group[size_t(j)] < 0) { group[size_t(j)] = int(trap.size()); st.push_back(j); }
        }
        trap.push_back(t);
    }
    std::sort(trap.begin(), trap.end(), [](const Trap& a, const Trap& b) { return a.size > b.size; });
    printf("%zu traps\n  size  x (blocks)      z               y            in from           by\n", trap.size());
    for (const Trap& t : trap) {
        const Node* const in = t.in >= 0 ? &node[size_t(t.in)] : nullptr;
        const Node* const out = in ? &node[size_t(in->from)] : nullptr;
        printf("%6zu %7.2f..%7.2f %7.2f..%7.2f %6.0f..%6.0f  %7.2f %6.0f %7.2f  %c%s\n", t.size, t.x0 / 1024, t.x1 / 1024, t.z0 / 1024, t.z1 / 1024, t.y0, t.y1,
               out ? out->x / 1024 : 0, out ? out->y : 0, out ? out->z / 1024 : 0, in ? in->how : '?', t.swims ? "  water" : "");
    }
    // What holds her there: whatever stops her at the edge, and how far over her feet it ends.
    for (size_t i = 0; i < trap.size() && i < 12; ++i) {
        const Trap& t = trap[i];
        struct Bar { int n = 0; float low = 1e9f, x = 0, z = 0, feet = 0; };
        std::map<std::pair<int, int>, Bar> bar;
        int no_room = 0;
        for (const Node& a : node) {
            const size_t k = size_t(&a - node.data());
            if (back[k] || a.x < t.x0 - 1 || a.x > t.x1 + 1 || a.z < t.z0 - 1 || a.z > t.z1 + 1 || a.y < t.y0 - 1 || a.y > t.y1 + 1) continue;
            for (int d = 0; d < 8; ++d) {
                const float p[3] = {a.x, a.swims ? kWaterY - 130 : a.y, a.z};
                const Stand s = slide(step_(p, std::sin(d * .7853982f) * cell, std::cos(d * .7853982f) * cell, a.swims ? 0.f : kProp, a.swims ? 260.f : kTall));
                if (s.stuck) { ++no_room; continue; }
                if (s.kind == NOTHING) continue;
                Bar& b = bar[{int(s.kind), s.index}];
                ++b.n;
                if (s.top - a.y < b.low) { b.low = s.top - a.y; b.x = a.x; b.z = a.z; b.feet = a.y; }
            }
        }
        std::vector<std::pair<std::pair<int, int>, Bar>> list(bar.begin(), bar.end());
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second.n > b.second.n; });
        static const char* const name[] = {"-", "ground", "house", "wall", "prop"};
        printf("trap %zu (%zu places), %d times no room at all:\n", i, t.size, no_room);
        for (size_t k = 0; k < list.size() && k < 7; ++k)
            printf("    %-6s %6d  %5d times, at the lowest %5.0f over her feet, at %.2f %.2f (feet %.0f)\n", name[list[k].first.first], list[k].first.second, list[k].second.n, list[k].second.low, list[k].second.x / 1024, list[k].second.z / 1024, list[k].second.feet);
    }
    close();
    return 0;
}
