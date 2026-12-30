// tools/cityview.cpp, when built with CITY_PLAY_VIEW. play NAME [tick [cell]]
#include "city_play.h"
#include "year_models.h"
#include "street_life.h"
#include "year_gl.h"
#include <sstream>
namespace trmod { namespace playview {
static std::string scene;
static int seen, frame, cell, mesh[yearmodel::kModels];
static std::vector<yeargl::Item> items;
static std::vector<yeargl::Glow> glows;
static void open(city::Loader load_, std::string& why) {
    if (!yeargl::open(load_,why)) { printf("no play: %s\n",why.c_str()); return; }
    highstreet::open();
    for (int i = 0; i < yearmodel::kModels; ++i) mesh[i] = yeargl::add(yearmodel::make(yearmodel::Id(i)));
}
static bool command(const std::string& name, std::istringstream& s) {
    if (name != "play") return false;
    seen = 0;
    s >> scene; if (!(s >> frame)) frame = 65;
    if (!(s >> cell)) cell = -1;
    return true;
}
static void before(city::View& v, std::vector<city::Moving>& loose, std::vector<city::Person>& folk) {
    v.rain = crowd::me.rain; v.wet = crowd::me.wet;
    if (scene.empty()) return;
    city::playground::preview(scene.c_str(),frame,v,cell);
    int x,y,z,tx,ty,tz;
    if (city::playground::camera(x,y,z,tx,ty,tz)) {
        using namespace kit;
        const V3 front = unit({float(tx-x),float(ty-y),float(tz-z)});
        const V3 right = unit({front.z,0,-front.x}), up = cross(right,front);
        const V3 row[] = {right,up,front*(-1)};
        for (int j = 0; j < 3; ++j) {
            v.rows[j*4] = row[j].x; v.rows[j*4+1] = row[j].y; v.rows[j*4+2] = row[j].z;
        }
        v.rows[3] = float(x-city::kX*1024); v.rows[7] = float(y-2560); v.rows[11] = float(z-city::kZ*1024);
    }
    items.clear(); glows.clear();
    city::playground::draw(mesh,items,glows,loose,folk);
}
static double samples[128];
static void after(const city::View& v) {
    if (scene.empty()) return;
    yeargl::draw(v,items,glows);
    samples[seen++%128] = yeargl::milliseconds();
}
static void measured() {
    if (scene.empty() || seen < 128) return;
    std::sort(samples,samples+128);
    printf("play %s %d, %zu items, gpu median %.4f p95 %.4f ms\n",scene.c_str(),frame,items.size(),samples[64],samples[121]);
    seen = 0;
}
} }
