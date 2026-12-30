// JOY q_folk. Exercise the actual passing and reply code without town data.
#include "../src/city_passing.h"
#include "../src/city_hum.h"
#include <cassert>
#include <set>
using namespace trmod;
using namespace trmod::walkers::passing;

int main() {
    View view{{0,1},{}};
    for (int i=0;i<32;++i) {
        view.front=ahead_of(i*.19634954f);
        auto r=right_of(view.front);
        assert(view.lens(view.front*(-2.3f)));
        assert(!view.lens(view.front*(-2.3f)+r*.8f));
        auto p=view.front*(-.49f);
        auto step=view.room(p,1.27f);
        assert(size(p+step)>1.2f && !view.lens(p+step));
        for (float sign : {-1.f,1.f}) {
            Bend bend;
            V2 v=bend.guide(view,view.front*4,view.front*(-1.4f),1.16f,1.f/30,sign);
            assert(dot(v,r)*sign<-.1f && dot(v,view.front)<-1 && size(v)<1.401f);
            // A contrary request in the next picture cannot turn him back.
            v=bend.guide(view,view.front*3.95f,view.front*(-1.4f),1.16f,1.f/30,-sign);
            assert(dot(v,r)*sign<-.1f);
        }
        View walking{view.front,view.front*1.45f};
        assert(!walking.lens(p) && !walking.running());
        V2 ahead=view.front*3+r*.12f;
        assert(dot(walking.room(ahead,1.2f),r)>1.f);
        walking.speed=view.front*4;
        assert(walking.running());
    }
    hum::reset(32,1997,[](uint32_t,hum::Person& p){ p.age=36; return true; });
    hum::recordings([](int,int line,uint32_t){ return hum::Take{line>=0?line:9000,1.f}; });
    std::set<int> seen;
    for (uint32_t id=0;id<20;++id) {
        hum::step(13,{},nullptr,0);
        assert(hum::answer(id,hum::Bump));
        assert(!hum::answer(id+1,hum::Hard));
        const hum::Speech* voice=nullptr;
        int n=hum::sounding(voice);
        assert(n==1 && voice->line>=0 && seen.insert(voice->line).second);
    }
    hum::step(13,{},nullptr,0);
    assert(!hum::reply_busy(true) && !hum::answer(24,hum::Bump));
}
