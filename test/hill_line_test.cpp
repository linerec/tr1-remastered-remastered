// An untouched festival loop alongside a second, steeper loop of different length.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "../src/ropeway.h"
using namespace trmod::rope;

static std::vector<Point> loop(float x, float rise) {
    std::vector<Point> out;
    float t = 0;
    V last;
    auto put = [&](float u, float z, float y, float v) {
        V p{M*(x+u), M*y, M*z};
        if (!out.empty()) t += len(p-last)/M/v;
        out.push_back({{p.x,p.y,p.z},t});
        last = p;
    };
    for (int s : {1,-1}) {
        for (int i = 0; i < 100; ++i) {
            const int j = s > 0 ? i : 100-i;
            put(s*2.6f,float(j),j*rise,i <= 4 || i > 96 ? .3f : 4.6f);
        }
        for (int j = 0; j < 40; ++j)
            put(s*2.6f*cosf(kPi*j/40), (s > 0 ? 100.f : 0.f)+s*2.6f*sinf(kPi*j/40), s > 0 ? 100*rise : 0, .3f);
    }
    put(2.6f,0,0,.3f);
    return out;
}

int main() {
    auto first = loop(0,0), second = loop(200,.49f);
    Line both, old;
    assert(old.route.bind(first.data(),int(first.size())));
    for (unsigned i=0;i<70;++i) for (float drop : {4.35f,2.35f}) {
        auto& rows = i<36 ? first : second;
        both.add(i,i*3.f,drop,rows.data(),int(rows.size()));
        if (i<36) old.add(i,i*3.f,drop);
    }
    assert(both.lines()==2 && both.way(1).stops.size()==2 && both.number(1,33)==69 && both.number(1,34)<0);
    for (int tick=0;tick<6000;++tick) {
        const double now = tick/30.;
        both.tick(now,{}); old.tick(now,{});
        for (int i=0;i<70;++i) {
            const auto& c=both.cabin[i];
            if (i<36) {
                const auto& a=old.cabin[i];
                assert(!len(c.now.p-a.now.p) && !len(c.hang-a.hang) && !len(c.rate-a.rate));
                for (int j=0;j<2;++j) assert(c.door[j]==a.door[j]);
            } else {
                assert(c.now.p.x>190*M && c.now.p.x<210*M);
                const auto& path=both.trip(i);
                assert(path.row==second.data());
                const float t=path.wrap(now+c.phase);
                assert(c.tied || c.door[Right]==path.door(t,Right));
                assert(!len(both.middle(i,4.35f)-V{c.now.p.x,c.now.p.y-4.35f*M,c.now.p.z}));
            }
        }
    }
    both.clear();
    assert(!both.lines() && both.cabin.empty());
    puts("70 cabins x 6000 ticks, first loop identical, second loop independent");
}
