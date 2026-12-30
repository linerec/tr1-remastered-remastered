// Temporary fittings of the Pavilion. Metres in the frame of pier::Plan.
#pragma once
#include <atomic>
#include <cmath>
#include <algorithm>
#include <mutex>

namespace trmod { namespace silk {
constexpr float screen=27.8f, deck=2.58f, floorY=.23f, stand=28.65f, place=-.45f;
constexpr int seats=40;
enum House { Packed, Meeting, Show, Stolen, Bow };
enum Reaction { Hush, Gasp, Laugh, Warning, Cheer };
inline std::atomic<unsigned> gong{0};
inline std::atomic<int> house{Packed}, reaction{Hush};
inline std::atomic<bool> held{false}, speaking{false};
inline std::atomic<int> passing{0};
inline bool playing(int h) { return h==Show || h==Bow; }
inline bool built(int h) { return playing(h) || h==Stolen; }
inline float row(int i) { return 21.f-1.38f*(i/8); }
inline float seat(int i) { return (i%8<4 ? -1.f : 1.f)*(1.08f+.68f*(i%4)); }
inline bool coats(int i) { return i==20 || i==21; }
enum Wood { Case, Cloth, Foot, Chair, Fallen, Stool, Rack, Mirror, Player, Music, Wick, Glass };
template<class F> void fittings(int h,F add) {
    for (float v : {-2.55f,2.55f})
        add(Case,28.10f,deck,v,.54f,.55f,1.48f);
    if (!built(h)) return;
    add(Cloth,screen,deck,0,.085f,2.54f,3.15f);
    for (float v : {-1.54f,1.54f}) add(Foot,screen,deck,v,.94f,.09f,.112f);
    add(Wick,screen+1.94f,deck,-1.63f,.22f,1.64f,.22f);
    add(Stool,28.7f,deck,1.43f,.38f,.44f,.38f);
    add(Rack,28.1f,deck,2.55f,.09f,2.14f,1.45f);
    add(Glass,28.1f,deck+.55f,-2.55f,.083f,1.52f,1.48f);
    add(Mirror,10.5f,floorY,-3.65f,.16f,3.86f,3.18f);
    if (playing(h)) add(Player,stand,deck,-1.35f,.43f,1.58f,.45f);
    add(Music,28.67f,deck,2.55f,.46f,1.68f,.5f);
    for (int i=0;i<seats;++i) {
        const bool down=h==Stolen && i==21;
        add(down ? Fallen : Chair,row(i)-(down?.23f:0.f),floorY,seat(i),
            down?.90f:.5f,down?.49f:.89f,.49f);
    }
}
template<class F> void obstacles(float u,float v,F box) {
    if (u<6 || u>33 || std::abs(v)>9) return;
    int id=50;
    const int h=house.load();
    fittings(h,[&](Wood,float x,float y,float z,float a,float b,float c) {
        ++id;
        if (std::abs(u-x)<3+a && std::abs(v-z)<3+c)
            box(id,x-a*.5f,y,z-c*.5f,x+a*.5f,y+b,z+c*.5f);
    });
}
// Kept separate from the engine's gate. Only the walking axes and the rod
// buttons are taken. Neither the mouse nor the camera fields are touched.
struct Pad { unsigned bits=0; short side=0,up=0; };
inline Pad pad;
inline unsigned poll(unsigned f,void* block) {
    if (!held.load(std::memory_order_relaxed)) return f;
    auto* axis=static_cast<short*>(block);
    pad.bits=f;
    if (axis) {
        pad.side=axis[0]; pad.up=axis[1];
        axis[0]=axis[1]=0;
    }
    return f & ~0x02001c7fu;
}
} }

namespace trmod { namespace silk {
struct Point {
    float x=0,y=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(float b) const { return {x*b,y*b}; }
    float len() const { return std::sqrt(x*x+y*y); }
};
inline Point unit(Point a) { return a*(1.f/(std::max)(.0001f,a.len())); }
constexpr float sill=.64f;
constexpr int links=12;
struct Picture {
    int act=0,beat=0,blink=0,age=0,turn=1,fallen=0,hand=0,answer=0;
    bool live=false,ready=false,encore=false;
    float gap=.025f,flip=1,reach=0,swing=0;
    Point pos{.72f,.86f},aim{},body[links+1]{},wrist{},impact{};
    int flash=0;
    bool sealed=false;
    Point grip(int i) const {
        return {-place+(i?.235f:-.235f)+.108f*pos.x,
            1.19f+.21f*(pos.y-.85f)+(i?.06f:-.06f)+.09f*reach};
    }
    Point heart() const { return body[3]; }
    int fires() const { return act<2 ? 0 : act==2 ? beat : act==3 ? 5-beat : 0; }
};
inline std::mutex lock;
inline Picture posted;
inline void post(const Picture& p) { std::lock_guard<std::mutex> guard(lock); posted=p; }
inline Picture read() { std::lock_guard<std::mutex> guard(lock); return posted; }
inline Point roof(int i) { return {-1.12f+i*.56f,.42f+.085f*((i*7)%3)}; }
constexpr int order[]={0,3,1,4,2};
} }
