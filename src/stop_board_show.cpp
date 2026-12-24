// See stop_board_show.h.
#define NOMINMAX
#include "stop_board_show.h"

#include <atomic>

#include "stop_board.h"
#include "year_gl.h"
#include "year_show.h"

namespace trmod { namespace stopboard {
namespace {
std::atomic<bool> g_gone{true};
}
void shut() { g_gone = true; }
void show(const std::vector<Stop>& stops) {
    static int board = -1, figures[10];
    static std::vector<yeargl::Item> items;
    if (!yeargl::ready()) { g_gone = true; return; }
    if (g_gone.exchange(false)) {
        board = yeargl::add(plate());
        for (int d = 0; d < 10; ++d) figures[d] = yeargl::add(figure(d));
    }
    items.clear();
    for (const Stop& p : stops) {
        const kit::V3 up = middle(p.yaw);
        const double at[3] = {double(p.x) + double(up.x), double(p.y) + double(up.y), double(p.z) + double(up.z)};
        const auto put = [&](int mesh, const kit::Mat& m) {
            yeargl::Item q;
            q.mesh = mesh;
            q.reach = 110 * 1024.f;
            yeargl::place(q, at, m);
            items.push_back(q);
        };
        put(board, face(p.yaw, 0));
        for (const Glyph& g : layout(p.no, p.n)) for (int side = 0; side < 2; ++side)
            put(figures[g.figure], face(p.yaw, side) * kit::move({g.x, g.y, kOut + 2}) * kit::scale(g.size, g.size, 1));
    }
    if (!items.empty()) yearshow::more(items, {}, {});
}
} }
