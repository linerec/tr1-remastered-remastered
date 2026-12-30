#pragma once
#include "over_core.h"
#include "city_physics.h"

namespace trmod { namespace city { namespace over {
// The street without traffic or the player. Also used by the offline body.
inline bool ray(Point a,Point b,Face& h) {
    const float from[]={a.x,a.y,a.z}, to[]={b.x,b.y,b.z};
    const auto hit=cityphys::ray(from,to);
    if (!hit.hit) return false;
    h={{hit.at[0],hit.at[1],hit.at[2]},{hit.normal[0],hit.normal[1],hit.normal[2]},
        hit.matter,hit.kind==cityphys::PROP ? hit.index : -1};
    return true;
}
inline Top floor(Point p,float rise) {
    const auto u=cityphys::under(p.x,p.y,p.z,rise,1);
    const bool smooth=u.kind==cityphys::PROP && (u.matter==cityphys::STEEL || u.matter==cityphys::PLASTIC ||
        u.matter==cityphys::WOOD);
    return {u.y,u.matter,u.matter==cityphys::WATER,smooth};
}
inline bool fits(Point p,float height,float radius) {
    return cityphys::space(p.x,p.y,p.z,height,radius);
}
inline World street() { return {ray,floor,fits}; }

void before(uint8_t* it,bool allowed,bool town,bool climbing);
bool after(uint8_t* it,climb::Motion* climb);
bool owns(uint8_t* it);
bool busy();
bool standing();
void support(float x,float y,float z,bool air,float& best);
void reset();

// The loose system uses cylinders, with its own positions and clock.
struct Furniture {
    struct Piece { Point p; float radius,half; int kind; } items[32];
    int count=0;
    void add(float x,float y,float z,float r,float h,int k) {
        if (count<32 && (h>=95 || (k==2 && h>=48)) && r>63) items[count++]={{x,y,z},r,h,k};
    }
    static int material(int k) { return k==2 ? cityphys::WOOD : k==6 ? cityphys::PLASTIC : cityphys::STEEL; }
    Top top(Point p,float rise,Top u) const {
        for (int i=0;i<count;++i) {
            const Piece& s=items[i];
            const float y=s.p.y+s.half;
            if (y>u.y && y<=p.y+rise && size(p-s.p)<=s.radius) u={y,material(s.kind),false,s.kind==16};
        }
        return u;
    }
    bool cast(Point a,Point b,Face& h) const {
        const Point v=unit(b-a);
        float best=size(b-a);
        bool found=false;
        for (int i=0;i<count;++i) {
            const Piece& s=items[i];
            if (std::fabs(a.y-s.p.y)>s.half) continue;
            const Point q=s.p-a;
            const float x=dot(q,v), r=s.radius*s.radius-dot(q,q)+x*x;
            if (r<=0) continue;
            const float d=x-std::sqrt(r);
            if (d<=0 || d>=best) continue;
            best=d; found=true;
            h={a+v*d,unit(a+v*d-s.p),material(s.kind)};
        }
        return found;
    }
};
inline bool exceptCar(Point p,float h,float radius,int thing) {
    cityphys::Walk a;
    a.pass[a.passes++]=thing;
    a.who=-1; a.radius=radius; a.height=h; a.climb=0;
    a.from[0]=a.to[0]=p.x; a.from[1]=a.to[1]=p.y; a.from[2]=a.to[2]=p.z;
    const auto s=cityphys::slide(a);
    return !s.stuck && s.over>=p.y+h && s.on<=p.y && std::hypot(s.pos[0]-p.x,s.pos[2]-p.z)<3;
}
// A vehicle has a curved skin under her soles and a flat collision
// rim under climb's hands. Join the two only on the same panel.
inline bool deckGrip(climb::Grip& g) {
    if (g.h.owner==~0u) return true;
    const Point q=g.at-g.n*192;
    const auto u=cityphys::under(q.x,q.y,q.z,46,12);
    if (u.kind!=cityphys::PROP || unsigned(u.index)!=(g.h.owner&0x7fffffffu) ||
        std::fabs(u.y-q.y)>46) return false;
    g.at.y=g.h.a.y=g.h.b.y=u.y;
    return true;
}
// The collision hull can stand above the cab or fill a gap beneath
// a wing mirror. Only the parked car carrying this step may be skipped.
inline bool deckRoom(Top (*floorAt)(Point,float),Point way,Point p,float h,float radius) {
    if (fits(p,h,radius)) return true;
    for (Point off : {Point{},way*(radius+36),way*(-radius-36)}) {
        const Top u=floorAt(p+off,400);
        if (u.car<0) continue;
        if (u.y>p.y+(size(off)>0 ? 55 : 6)) return false;
        if (p.y-u.y<300) return exceptCar(p,h,radius,u.car);
    }
    return false;
}
} } }
