// The editor and gameplay use the same footprints. TR units, Y down.
#include "../src/home_furniture.h"
#include <cstdio>
#include <climits>

using namespace trmod::furniture;
static int bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++bad; } } while (0)
constexpr unsigned all = Desk | Hall | Bench | Coats;
static bool same(Point a, Point b) { return a.x == b.x && a.z == b.z; }
static bool clear(int room, Point p) {
    for (const Box& b : kBoxes) {
        if (b.room != room) continue;
        int x = p.x < b.x0 ? b.x0-p.x : p.x > b.x1 ? p.x-b.x1 : 0;
        int z = p.z < b.z0 ? b.z0-p.z : p.z > b.z1 ? p.z-b.z1 : 0;
        if (x*x + z*z < kRadius*kRadius) return false;
    }
    return true;
}
int main() {
    CHECK(!visible(false,true,true,true));
    CHECK(visible(true,false,true,true) == (Hall|Bench|Coats)); // HD table without the prop pass
    CHECK(visible(true,false,true,false) == (Bench|Coats));
    CHECK(visible(true,true,false,false) == (Bench|Coats));
    CHECK(visible(true,true,false,true) == (Hall|Bench|Coats));
    CHECK(visible(true,true,true,false) == all); // classic table in the prop pass
    CHECK(visible(true,true,true,true) == all);
    CHECK(blocked(all,7,-1280,{38912,49024},0,-32));
    CHECK(!blocked(all,7,-1280,{38912,49024},0,32));
    CHECK(!blocked(all,7,-1280,{38912,49024},23,-23));
    CHECK(!blocked(all,7,-1280,{38912,49024},32,0));
    CHECK(!blocked(all,7,-1320,{38912,49024},0,-32));
    CHECK(!blocked(all,7,-1280,{38912,49056},0,-32));
    CHECK(!blocked(Hall,7,-1280,{38912,49024},0,-32));
    CHECK(blocked(all,11,2560,{58030,42681},32,0));
    CHECK(blocked(all,100,-1280,{47510,48636},23,-23));
    CHECK(!blocked(all,100,-1280,{47510,48636},-23,-23));
    Track t;
    const Point inside{38872,48718}; // reported save, inside the writing desk
    CHECK(same(t.move(all,7,-1280,inside),{38872,49024}));
    CHECK(same(t.move(all,8,-1280,inside),inside));
    CHECK(same(t.move(0,7,-1280,inside),inside));
    CHECK(same(t.move(all,7,-1705,inside),inside));
    CHECK(same(t.move(all,7,2560,inside),inside));
    t.move(all,7,-1280,{38912,49100});
    CHECK(same(t.move(all,7,-1280,{38912,48588}),{38912,49024})); // fast stride
    CHECK(same(t.move(all,7,-1280,{39012,48948}),{39012,49024})); // slide along front
    for (int i=0;i<30;++i) CHECK(same(t.move(all,7,-1280,{39012,48948}),{39012,49024}));
    CHECK(same(t.move(all,7,-1280,{39012,49092}),{39012,49092})); // immediate retreat
    t.move(all,7,-1280,{INT_MIN,INT_MAX});
    CHECK(same(t.move(all,7,-1280,{38932,49090}),{38932,49090})); // phone mark
    CHECK(same(t.move(all,7,-1280,{38400,48891}),{38400,48891})); // native chair
    CHECK(same(t.move(all,11,2560,{58262,42600}),{58030,42600}));
    t = {}; // script releases the actor at the mark, with no preceding stride
    CHECK(same(t.move(all,11,2560,{58153,42288}),{58153,42288})); // hall call mark
    CHECK(same(t.move(all,100,-1280,{46900,49664}),{46900,49664})); // entry mark
    CHECK(same(t.move(all,100,-1280,{46900,48229}),{46900,48636}));
    CHECK(same(t.move(all,100,-1280,{48027,49664}),{47510,49664}));
    for (const auto& b : kBoxes) {
        for (int z=b.z0-135;z<=b.z1+135;z+=23) {
            for (int x=b.x0-135;x<=b.x1+135;x+=29) {
                Track fresh;
                Point p = fresh.move(all,b.room,b.floor,{x,z});
                CHECK(clear(b.room,p));
                CHECK(same(fresh.move(all,b.room,b.floor,p),p));
            }
        }
    }
    printf("%s\n",bad ? "FAIL" : "ALL PASS");
    return bad ? 1 : 0;
}
