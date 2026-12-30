// One control clock for boarding, the view from the carriage and the safe landing.
// Optional argument: check the paths in an actual pair of city and rooms files as well.
#include "../src/city_under.h"
#include "../src/city_data.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace trmod;
using namespace city::under;
#define CHECK(q) do { if (!(q)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #q); std::exit(1); } } while (0)

static void timetable() {
    int tested = 0;
    for (int end : {Down, Up}) {
        Line l;
        l.here = end;
        for (int t = 0; t < Period; ++t) {
            CHECK(l.tick == t);
            CHECK(!l.can("ku_edge"));
            CHECK(l.door() >= 0 && l.door() <= 1);
            if (l.door() > 0) CHECK(l.offset() == 0);
            CHECK(l.can("ku_board") == (t >= Open && t < Close));
            Line r = l;
            r.use("ku_board");
            CHECK(!r.busy());
            r.use("ku_coin");
            r.use("ku_board");
            CHECK(r.busy() == l.open() && r.ticket != r.busy());
            if (r.busy()) {
                CHECK(r.door() == 1);
                ++tested;
                int n = 0, rolling = 0;
                float d = 0;
                while (r.busy()) {
                    CHECK(++n <= Period);
                    CHECK(!r.can("ku_steps") && !r.can("ku_private"));
                    if (r.trip >= Leave + 4*Hz && r.trip <= Leave + 36*Hz) { ++rolling; CHECK(r.speed()==1); }
                    CHECK(r.distance() >= d - .0001f);
                    d = r.distance();
                    r.step(end, n<Hz ? 23.99f : 1.f);
                }
                CHECK(rolling == 32*Hz+1 && n+t == Period+Open);
                CHECK(std::fabs(d - 336.f)<.001f);
                CHECK(r.move.room == (end == Down ? Up : Down) && r.open());
                CHECK(r.move.z > -10 && r.move.z < -7 && r.move.x == 3);
            }
            l.step(end, 17);
        }
        l.step(end, 1);
        CHECK(l.night && l.can("ku_edge") && !l.can("ku_board") && l.minutes()==16);
        l.use("ku_edge");
        CHECK(l.move.room==Lost);
        l.step(Lost, 2);
        l.use("ku_find");
        CHECK(l.found && !l.can("ku_find"));
        l.use("ku_back");
        CHECK(l.move.room==end);
        l.step(end, 5);
        CHECK(!l.night && l.tick==0 && !l.can("ku_edge"));
        l.use("ku_private");
        CHECK(l.move.room==Lost);
        l.step(Lost, 5);
        l.use("ku_back");
        CHECK(l.move.room==end);
        for (int way : {end, end-2}) {
            l.step(way, 3);
            l.use("ku_steps");
            CHECK(l.busy());
            // At once when the other half is there; as long as it takes while it is not.
            int steps=0;
            for (; l.busy() && steps<Whole; ++steps) { CHECK(l.shade()>=0 && l.shade()<=1); l.step(way, 3); }
            CHECK(steps==1 && l.shade()==1);
            CHECK(!l.busy() && l.move.room == (way==end ? end-2 : end));
            for (int i=0; i<Veil; ++i) l.step(l.move.room, 3);
            CHECK(l.shade()==0);
            l.step(way, 3); l.use("ku_steps"); l.ready=false;
            for (steps=0; steps<90; ++steps) l.step(way, 3);
            CHECK(l.busy());
            l.ready=true;
            for (steps=0; l.busy() && steps<Whole; ++steps) l.step(way, 3);
            CHECK(steps<=Veil);
        }
    }
    CHECK(tested == 900);
    std::printf("All 3600 platform ticks, %d departures that never stop on the way, both stairs and both night returns OK\n", tested);
}

static void paths(const std::wstring& folder) {
    city::File street;
    rooms::File f;
    std::string why;
    CHECK(street.load((folder+L"/city.trc").c_str(), why));
    CHECK(f.load((folder+L"/rooms.trr").c_str(), why));
    size_t np, nh, ng, nu;
    const auto* plans = f.get<rooms::Plan>("PLAN", np);
    const auto* houses = street.get<rooms::House>("ROOM", nh);
    const auto* grid = f.get<uint8_t>("NAVG", ng);
    const auto* uses = f.get<rooms::Use>("USES", nu);
    CHECK(plans && houses && grid && uses);
    int seen = 0;
    for (size_t i = 0; i < np; ++i) {
        const auto& p = plans[i];
        const int at = place(p.name);
        if (at < 0) continue;
        CHECK(!(seen & (1<<at)));
        seen |= 1<<at;
        const auto* h = std::find_if(houses, houses+nh, [&](const rooms::House& q) { return !std::strncmp(p.name,q.name,16); });
        CHECK(h < houses+nh && h->w == p.w && h->d == p.d);
        if (at == Car || at == Stair) continue;
        const int w = int(p.nx), n = w*int(p.nz);
        const auto cell = [&](float x, float z) { return int((x+p.w*.5f)*5)+w*int((z+.35f+p.d)*5); };
        const int start = at == Lost ? cell(5,-2.5f) : at >= Down ? cell(3,-8.95f) : cell(0,-.23f);
        std::vector<int> queue;
        std::vector<unsigned char> visited(n);
        const auto visit = [&](int j) {
            if (j>=0 && j<n && !visited[j] && grid[p.nav+j]) { visited[j] = 1; queue.push_back(j); }
        };
        visit(start);
        CHECK(!queue.empty());
        for (size_t j = 0; j < queue.size(); ++j) {
            const int k = queue[j];
            if (k%w) visit(k-1);
            if (k%w!=w-1) visit(k+1);
            visit(k-w); visit(k+w);
        }
        if (at != Lost) {
            CHECK(visited[cell(0,at>=Down ? -1.48f : -7.87f)]);
            CHECK(visited[cell(1.72f,at>=Down ? -3.15f : -6.3f)]);
        }
        if (at == Down || at == Up) {
            CHECK(visited[cell(-1.48f,-4.2f)] && visited[cell(-3,-9.4f)]);
            for (int j=0; j<w; ++j) CHECK(!visited[cell(0,-11)/w*w+j]);
        }
        for (unsigned j=0; j<p.uses[1]; ++j) {
            const auto& u = uses[p.uses[0]+j];
            if (u.reach < 0) continue;
            bool reached = false;
            for (int k : queue) {
                const float x = (k%w+.5f)*.2f-p.w*.5f, z = (k/w+.5f)*.2f-p.d-.35f;
                if (std::hypot(x-u.p[0],z-u.p[2]) <= u.reach) reached = true;
            }
            CHECK(reached);
        }
        std::printf("%.16s: %zu linked cells; all actions reached\n", p.name, queue.size());
    }
    CHECK(seen == (1<<Count)-1);
}
int wmain(int argc, wchar_t** argv) {
    timetable();
    if (argc > 1) paths(argv[1]);
    return 0;
}
