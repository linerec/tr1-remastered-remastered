#include "street_life.h"
#include "street_day.h"
#include "city_data.h"
#include "street_hours.h"
#include "city_seats.h"

#include <atomic>
#include <cstring>

namespace trmod { namespace highstreet {
namespace {
using namespace kit;
enum Model {
    Dove, DoveHead, DoveWing, DoveFoot, Gull, GullHead, GullWing, GullFoot,
    Sparrow, SparrowHead, SparrowWing, SparrowFoot, Block, Shadow, Page, Leaf, Bag,
    Flag, Hem, Sign, Flowers, Puff, Drip, Chair, Table, Trolley, Crate, Easel, Case, Coin, Models
};
constexpr Hook hooks[] = {
    {Fringe,198.821f,267.791f,1080,84.3f,2030}, {Fringe,205.704f,270.77f,1060,-99.8f,1710},
    {Pennants,202.18f,269.94f,2660,0,8740},
    {Fringe,206.43f,267.06f,1248,-99.8f,1024},
    {Board,197.83f,271.53f,1520,-18.6f,560}, {Basket,206.54f,268.61f,1480,-99.8f,427}
};
struct State {
    int mesh[Models] = {}, milk = -1, van = -1;
    std::vector<float> roof;
    std::vector<yeargl::Item> things;
    std::vector<city::Person> folk;
    V3 eye, breeze, right, up, ahead;
    float width = 0;
    Visitor her;
    float wind = 0, t = 0, dt = 0;
    double last = -1;
    Flight flock[3];
    Sound ears = nullptr;
    Occupied busy = nullptr;
    float dry = 1;
    int day = -1;
    float ox = 0, oz = 0;
    year::Sun sun = {};
    float daylight = 1;
    bool same = false, on[Jobs] = {};
} st;
std::atomic<bool> bang{false};
void model(int id, const Mesh& mesh) { st.mesh[id] = yeargl::add(mesh); }
#include "street_models.inl"
#include "street_fittings.inl"

V3 point(const float* p) { return {p[0],p[1],p[2]}; }
V3 ground(V3 p, float rise = 0) {
    const float x = st.ox+p.x, z = st.oz+p.z;
    p.y = city::height(x,z) - ((city::lies(x,z)&8) ? 48.f : 0.f) + rise;
    return p;
}
bool outside(V3 p, float margin) {
    const V3 d = p-st.eye;
    return st.width>0 && dot(d,st.ahead)+margin*(1+st.width)<std::abs(dot(d,st.right))*st.width;
}
float fade(V3 p) { return ease((sq(53*M)-flat(p-st.eye))/(sq(53*M)-sq(40*M))); }
yeargl::Item& put(int id, V3 p, const Mat& m = {}, uint32_t rgb = 0xFFFFFF, float alpha = 1) {
    yeargl::Item& q = st.things.emplace_back();
    q.mesh = st.mesh[id];
    p = p + m.t;
    for (int j=0;j<3;++j) {
        std::copy_n(m.m[j],3,q.m[j]);
        const float c = float((rgb >> (16-8*j))&255)/255;
        q.tint[j] = c*c;
    }
    q.m[0][3]=p.x; q.m[1][3]=p.y; q.m[2][3]=p.z;
    q.tint[3] = alpha*fade(p);
    return q;
}
void rod(V3 a, V3 b, float size, uint32_t rgb) {
    const V3 d = b-a;
    put(Block,(a+b)*.5f,ry(bearing(d))*rx(-std::atan2(d.y,std::sqrt(flat(d))))*scale(size,size,length(d)),rgb);
}
void noise(const char* what, V3 at, float volume) {
    const float k = 1-dot(at-st.eye,at-st.eye)/sq(19*M);
    if (st.ears && k>0) {
        const float p[3] = {at.x,at.y,at.z};
        st.ears(what,p,volume*k);
    }
}
bool beat(float time) { return time>=0 && time<st.dt; }

#include "street_birds.inl"
#include "street_wind.inl"
#include "street_weather.inl"
#include "street_work.inl"
#include "street_run.inl"
} // namespace

void open(Occupied busy) {
    st = {};
    st.busy = busy;
    st.things.reserve(768);
    st.folk.reserve(48);
    small_models(); fittings();
    st.milk = city::prop("milk_float"); st.van = city::prop("van_large");
    // Body rows only. Wheel, glass and door rows keep their original numbers.
    size_t n = 0;
    const auto* file = city::file();
    const char* names = file ? file->get<char>("PNAM",n) : nullptr;
    char base[80];
    for (size_t pos=0; pos<n;) {
        const char* name = names+pos;
        const size_t l = strnlen(name,n-pos);
        if (l==n-pos) break;
        const bool body = l>5 && !std::strcmp(name+l-5,".body");
        const size_t len = std::min(sizeof(base)-1,body ? l-5 : l);
        std::copy_n(name,len,base); base[len]=0;
        const auto* seat = city::car_seat(base);
        st.roof.push_back(seat ? seat->tall : 0.f);
        pos += l+1;
    }
}
void perform(const Bird& b, std::vector<yeargl::Item>& out) {
    pose_bird(b.gull ? Gull : Dove,b.p,b.yaw,b.air,b.bank,b.flap,b.stride,b.pick,b.seed,b.time,false,
        [&](int id,V3 p,const Mat& m,uint32_t rgb) {
            auto& item = out.emplace_back();
            item.mesh = st.mesh[id]; p = p+m.t;
            for (int i=0;i<3;++i) {
                std::copy_n(m.m[i],3,item.m[i]);
                const float c = float((rgb>>(16-8*i))&255)/255;
                item.tint[i] = c*c;
            }
            item.m[0][3]=p.x; item.m[1][3]=p.y; item.m[2][3]=p.z;
        });
}
void shot() { bang.store(true,std::memory_order_relaxed); }
const Hook* hangs(int& count) { count = int(std::size(hooks)); return hooks; }
V3 sway(float x, float y, float z) {
    const float a = x*.002f+z*.0013f+y*.00071f;
    return st.breeze*(M*st.wind*(.26f+.21f*std::sin(a+st.t*2.4f)+.09f*std::sin(st.t*4-a)));
}
void draw(const city::View& v, Visitor her, float warm, Sound ears,
          const std::vector<city::Person>& crowd, std::vector<city::Moving>& props) {
    st.things.clear(); st.folk.clear();
    const bool shot_now = bang.exchange(false,std::memory_order_relaxed);
    double o[3];
    city::origin(o);
    st.eye = {float(v.rows[3]-o[0]),float(o[1]-v.rows[7]),float(v.rows[11]-o[2])};
    if (!near_street(st.eye) || !yeargl::ready() || v.only) return;
    if (v.day!=st.day || v.seconds<st.last) {
        for (Flight& f : st.flock) f = {};
        st.last = -1; st.day = v.day;
        st.sun = year::sun_hours(v.day);
    }
    st.ox=float(o[0]); st.oz=float(o[2]);
    st.same = st.last==v.seconds;
    st.dt = st.last<0 || v.seconds-st.last>.5 ? 0 : float(v.seconds-st.last);
    st.last = v.seconds;
    st.t = float(std::fmod(v.seconds,86400.));
    st.her = her; st.ears = ears;
    st.wind = clip(v.wind); st.breeze = {-v.from[0],0,-v.from[1]};
    st.right = {v.rows[0],-v.rows[1],v.rows[2]};
    st.ahead = {-v.rows[8],v.rows[9],-v.rows[10]};
    st.width = std::abs(v.proj[0]);
    st.up = {v.rows[4],-v.rows[5],v.rows[6]};
    st.dry = (1-clip(v.rain*6))*(1-clip(v.wet))*(1-clip(v.snow));
    st.daylight = ease(3*(v.hour-st.sun.rise+.4f))*ease(3*(st.sun.set+.3f-v.hour));
    birds(v,shot_now,crowd,props);
    wind(v,crowd);
    business(v,props);
    water(v,warm,crowd,props);
    // Leave a border for things that cast their shadow into the picture. Keep the order
    // of the translucent pieces, and never trim or reorder the city's own lists.
    st.things.erase(std::remove_if(st.things.begin(),st.things.end(),[](const yeargl::Item& q) {
        return q.tint[3]<=.001f || outside({q.m[0][3],q.m[1][3],q.m[2][3]},1700);
    }),st.things.end());
}
void join(std::vector<city::Person>& folk) { folk.insert(folk.end(),st.folk.begin(),st.folk.end()); }
const std::vector<yeargl::Item>& items() { return st.things; }
} }
